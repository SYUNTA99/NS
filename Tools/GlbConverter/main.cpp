#include "GlbConverter.h"

#if defined(NS_GLB_CONVERTER_APP)
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/StringUtils.h"

#include <meshoptimizer.h>

#include <cctype>
#include <cstdio>
#include <limits>
#endif
#include "NSlib/Core/Types.h"

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Animation/AnimClip.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <array>
#include <string>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <type_traits>
#include <unordered_map>

#define CGLTF_IMPLEMENTATION
#pragma warning(push, 0)
#include "cgltf.h"
#pragma warning(pop)

#include <unordered_set>

namespace NS
{
    namespace
    {
        inline void NormalizeJointWeights(std::array<uint32, 4>& joints, Float4& weights) noexcept
        {
            const float sum = weights.x + weights.y + weights.z + weights.w;
            if (sum < 1e-8f)
            {
                joints = {0u, 0u, 0u, 0u};
                weights = {1.0f, 0.0f, 0.0f, 0.0f};
                return;
            }
            const float inv = 1.0f / sum;
            weights = {weights.x * inv, weights.y * inv, weights.z * inv, weights.w * inv};
        }

        //! position / translation を Z 反転で右手系から左手系へ変換する
        template <typename Components>
        [[nodiscard]] inline Components MirrorZ(Components v) noexcept
        {
            v.z = -v.z;
            return v;
        }

        template <typename Rotation>
        [[nodiscard]] inline Rotation MirrorQuaternionZ(Rotation q) noexcept
        {
            q.x = -q.x;
            q.y = -q.y;
            return q;
        }

        //! cgltf の列を、行ベクトル規約で使うために Float4x4 の行へ格納する
        [[nodiscard]] inline Float4x4 ReadColumnMajorMatrix(const float (&m)[16]) noexcept
        {
            return std::bit_cast<Float4x4>(m);
        }

        //! inverseBind を Z 反転で右手系から左手系へ変換する
        [[nodiscard]] inline Matrix ConjugateZMatrix(const Matrix& m) noexcept
        {
            const Matrix s = Matrix::Scale(1.0f, 1.0f, -1.0f);
            return s * m * s;
        }

        [[nodiscard]] inline std::vector<uint32> TopologicalSortBones(std::vector<Anim::Bone>& bones) noexcept
        {
            const std::size_t boneCount = bones.size();
            std::vector<uint32> oldToNew(boneCount, 0u);
            std::vector<bool> emitted(boneCount, false);
            std::vector<Anim::Bone> sorted;
            sorted.reserve(boneCount);

            bool progress = true;
            while (sorted.size() < boneCount && progress)
            {
                progress = false;
                for (std::size_t i = 0; i < boneCount; ++i)
                {
                    if (emitted[i])
                    {
                        continue;
                    }
                    const int parent = bones[i].parentIndex;
                    if (parent < 0 || emitted[static_cast<std::size_t>(parent)])
                    {
                        oldToNew[i] = static_cast<uint32>(sorted.size());
                        sorted.push_back(bones[i]);
                        emitted[i] = true;
                        progress = true;
                    }
                }
            }

            // 頂点の joint index を張り替える表に穴を作らないよう、残った骨も末尾に積む
            for (std::size_t i = 0; i < boneCount; ++i)
            {
                if (!emitted[i])
                {
                    oldToNew[i] = static_cast<uint32>(sorted.size());
                    sorted.push_back(bones[i]);
                }
            }

            for (Anim::Bone& bone : sorted)
            {
                if (bone.parentIndex >= 0)
                {
                    bone.parentIndex = static_cast<int>(oldToNew[static_cast<std::size_t>(bone.parentIndex)]);
                }
            }
            bones = std::move(sorted);
            return oldToNew;
        }

        // 解析結果は .glb の本体のバイト列を指すので、呼び出し元のバイト列より先に壊す
        struct CgltfGuard
        {
            cgltf_data* data = nullptr;
            ~CgltfGuard()
            {
                if (data != nullptr)
                {
                    cgltf_free(data);
                }
            }
        };

        const cgltf_accessor* FindAttribute(const cgltf_primitive& prim,
                                            cgltf_attribute_type type,
                                            cgltf_int setIndex)
        {
            for (cgltf_size i = 0; i < prim.attributes_count; ++i)
            {
                const cgltf_attribute& attribute = prim.attributes[i];
                if (attribute.type == type && attribute.index == setIndex)
                {
                    return attribute.data;
                }
            }
            return nullptr;
        }

        using ReadFileFunction = decltype(GltfFileDesc::readFile);

        // cgltf が外部のバッファを開く代わりに、user_data の ReadFileFunction で読む
        cgltf_result ReadExternalFile(const cgltf_memory_options*,
                                      const cgltf_file_options* fileOptions,
                                      const char* path,
                                      cgltf_size* size,
                                      void** data)
        {
            const ReadFileFunction* readFile = static_cast<const ReadFileFunction*>(fileOptions->user_data);
            if (readFile == nullptr || !*readFile)
            {
                return cgltf_result_file_not_found;
            }
            const std::optional<std::vector<std::byte>> bytes = (*readFile)(path);
            if (!bytes)
            {
                return cgltf_result_file_not_found;
            }
            cgltf_size length = bytes->size();
            if (size != nullptr && *size != 0)
            {
                if (bytes->size() < *size)
                {
                    return cgltf_result_io_error;
                }
                length = *size;
            }
            // 確保の仕方は ReleaseExternalFile と対にする
            void* copy = std::malloc(std::max<cgltf_size>(length, 1));
            if (copy == nullptr)
            {
                return cgltf_result_out_of_memory;
            }
            std::memcpy(copy, bytes->data(), length);
            if (size != nullptr)
            {
                (*size) = length;
            }
            (*data) = copy;
            return cgltf_result_success;
        }

        void ReleaseExternalFile(const cgltf_memory_options*,
                                 const cgltf_file_options*,
                                 void* data,
                                 cgltf_size)
        {
            std::free(data);
        }

        bool OpenGltf(const GltfFileDesc& file, CgltfGuard& outFile)
        {
            const std::string path{file.name};
            cgltf_options options{};
            // cgltf は user_data を読むだけで書かない
            options.file.read = &ReadExternalFile;
            options.file.release = &ReleaseExternalFile;
            options.file.user_data = const_cast<ReadFileFunction*>(&file.readFile);
            cgltf_result result = cgltf_parse(&options, file.bytes.data(), file.bytes.size(), &outFile.data);
            if (result != cgltf_result_success)
            {
                NS_LOG_ERROR("glTF を解析できない: {} (code={})", path, static_cast<int>(result));
                return false;
            }

            // cgltf は最後の区切りまでを基準として uri を繋ぐので、フォルダの後ろに区切りを足す
            std::string base{file.baseDirectory};
            if (!base.empty() && base.back() != '/' && base.back() != '\\')
            {
                base += "/";
            }
            result = cgltf_load_buffers(&options, outFile.data, base.c_str());
            if (result != cgltf_result_success)
            {
                NS_LOG_ERROR("glTF の buffer を読めない: {} (code={})", path, static_cast<int>(result));
                return false;
            }

            // accessor の読み出しは添字の範囲を見ないので、数の食い違いと親子の循環をここで断る
            result = cgltf_validate(outFile.data);
            if (result != cgltf_result_success)
            {
                NS_LOG_ERROR("glTF の中身が壊れている: {} (code={})", path, static_cast<int>(result));
                return false;
            }
            return true;
        }

        // KHR_draco_mesh_compression が必須拡張に含まれるか
        bool RequiresDraco(const cgltf_data& model)
        {
            for (cgltf_size i = 0; i < model.extensions_required_count; ++i)
            {
                const char* ext = model.extensions_required[i];
                if (ext != nullptr && std::strcmp(ext, "KHR_draco_mesh_compression") == 0)
                {
                    return true;
                }
            }
            return false;
        }

        // 世界変換行列の 3×3 部分の逆転置を余因子で求める
        // TODO: 行列式が負の node は未対応。法線と三角形の表裏が逆になる
        [[nodiscard]] std::array<Float3, 3> ComputeNormalMatrix(const Float4x4& world)
        {
            const auto& m = world.m;
            const float a = m[0][0], b = m[1][0], c = m[2][0];
            const float d = m[0][1], e = m[1][1], f = m[2][1];
            const float g = m[0][2], h = m[1][2], i = m[2][2];
            return {Float3{e * i - f * h, f * g - d * i, d * h - e * g},
                    Float3{c * h - b * i, a * i - c * g, b * g - a * h},
                    Float3{b * f - c * e, c * d - a * f, a * e - b * d}};
        }

        [[nodiscard]] Float3 ReadFloat3(const cgltf_accessor& accessor, cgltf_size index, Float3 fallback = {}) noexcept
        {
            float values[3] = {fallback.x, fallback.y, fallback.z};
            cgltf_accessor_read_float(&accessor, index, values, 3);
            return {values[0], values[1], values[2]};
        }

        // NORMAL がない形では、面法線を面積で重み付けして右手系の滑らかな法線をローカル空間で計算
        std::vector<Float3> ComputeSmoothNormals(const cgltf_primitive& prim,
                                                 const cgltf_accessor& posAcc,
                                                 cgltf_size vertexCount)
        {
            std::vector<Float3> positions(vertexCount);
            for (cgltf_size i = 0; i < vertexCount; ++i)
            {
                positions[i] = ReadFloat3(posAcc, i);
            }

            std::vector<Float3> normals(vertexCount);
            cgltf_size count = vertexCount;
            if (prim.indices != nullptr)
            {
                count = prim.indices->count;
            }
            for (cgltf_size t = 0; t + 2 < count; t += 3)
            {
                cgltf_size i0 = t;
                cgltf_size i1 = t + 1;
                cgltf_size i2 = t + 2;
                if (prim.indices != nullptr)
                {
                    i0 = cgltf_accessor_read_index(prim.indices, t);
                    i1 = cgltf_accessor_read_index(prim.indices, t + 1);
                    i2 = cgltf_accessor_read_index(prim.indices, t + 2);
                }

                if (i0 >= vertexCount || i1 >= vertexCount || i2 >= vertexCount)
                {
                    continue;
                }

                const Float3& a = positions[i0];
                const Float3& b = positions[i1];
                const Float3& c = positions[i2];
                const Vector3 face = Cross({b.x - a.x, b.y - a.y, b.z - a.z},
                                           {c.x - a.x, c.y - a.y, c.z - a.z});
                for (const cgltf_size index : {i0, i1, i2})
                {
                    Float3& normal = normals[index];
                    normal.x += face.x;
                    normal.y += face.y;
                    normal.z += face.z;
                }
            }
            for (Float3& normal : normals)
            {
                if (Dot(normal, normal) < 1e-12f)
                {
                    normal = {0.0f, 0.0f, 1.0f};
                }
            }
            return normals;
        }

        [[nodiscard]] Float2 ReadVertexUv(const cgltf_accessor* uvAcc, cgltf_size index) noexcept
        {
            float uv[2] = {0.0f, 0.0f};
            if (uvAcc != nullptr)
            {
                cgltf_accessor_read_float(uvAcc, index, uv, 2);
            }
            return {uv[0], uv[1]};
        }

        [[nodiscard]] Float3 ReadVertexNormalRightHanded(const cgltf_accessor* normalAcc,
                                                         const std::vector<Float3>& computedNormals,
                                                         cgltf_size index) noexcept
        {
            if (normalAcc != nullptr)
            {
                return ReadFloat3(*normalAcc, index, {0.0f, 0.0f, 1.0f});
            }
            return computedNormals[index];
        }

        // primitive の index に baseVertex を足して積み、この primitive の三角形だけ巻き順を右手から左手へ反転する
        void AppendIndicesLeftHanded(const cgltf_primitive& prim,
                                     uint32 baseVertex,
                                     cgltf_size vertexCount,
                                     std::vector<uint32>& outIndices)
        {
            const std::size_t indexStart = outIndices.size();
            if (prim.indices != nullptr)
            {
                const cgltf_size indexCount = prim.indices->count;
                outIndices.reserve(outIndices.size() + indexCount);
                for (cgltf_size i = 0; i < indexCount; ++i)
                {
                    outIndices.push_back(baseVertex +
                                         static_cast<uint32>(cgltf_accessor_read_index(prim.indices, i)));
                }
            }
            else
            {
                outIndices.reserve(outIndices.size() + vertexCount);
                for (cgltf_size i = 0; i < vertexCount; ++i)
                {
                    outIndices.push_back(baseVertex + static_cast<uint32>(i));
                }
            }

            // 範囲ごとに描くので、三角形の途中で終わる余りの添字を次の primitive へ持ち越さない
            const std::size_t remainder = (outIndices.size() - indexStart) % 3;
            if (remainder != 0)
            {
                NS_LOG_WARN("添字の数が 3 の倍数でない primitive がある。余りの {} 個を捨てる", remainder);
                outIndices.resize(outIndices.size() - remainder);
            }

            for (std::size_t t = indexStart; t + 2 < outIndices.size(); t += 3)
            {
                std::swap(outIndices[t + 1], outIndices[t + 2]);
            }
        }

        //! 1 つの primitive と、それを置く世界変換 (スキンの経路では使わない)
        struct PrimitiveEntry
        {
            const cgltf_primitive* primitive = nullptr;
            Float4x4 world{};
        };

        //! 素材ごとに最初に出た順で primitive を分ける。同じ素材の中では元の順を保つ
        std::vector<std::vector<PrimitiveEntry>> GroupByMaterial(const std::vector<PrimitiveEntry>& entries)
        {
            std::vector<const cgltf_material*> order;
            std::vector<std::vector<PrimitiveEntry>> groups;
            for (const PrimitiveEntry& entry : entries)
            {
                const std::vector<const cgltf_material*>::iterator found =
                    std::ranges::find(order, entry.primitive->material);
                std::size_t index = static_cast<std::size_t>(found - order.begin());
                if (found == order.end())
                {
                    order.push_back(entry.primitive->material);
                    groups.emplace_back();
                }
                groups[index].push_back(entry);
            }
            return groups;
        }

        //! 画像のファイル名の頭。指定が無ければ glTF のファイル名を使う
        std::string ImageFilePrefix(const GltfFileDesc& file)
        {
            if (!file.imageFilePrefix.empty())
            {
                return std::string{file.imageFilePrefix};
            }
            const std::size_t slash = file.name.find_last_of("/\\");
            if (slash == std::string_view::npos)
            {
                return std::string{file.name};
            }
            return std::string{file.name.substr(slash + 1)};
        }

        bool EndsWithIgnoringCase(std::string_view text, std::string_view suffix)
        {
            if (text.size() < suffix.size())
            {
                return false;
            }
            const std::string_view tail = text.substr(text.size() - suffix.size());
            return std::ranges::equal(tail, suffix, [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        }

        //! 書き出す画像の拡張子。読み込み側の WIC が確実に読める png と jpg 以外は空
        std::string ImageExtension(const cgltf_image& image)
        {
            std::string_view type;
            if (image.mime_type != nullptr)
            {
                type = image.mime_type;
            }
            else if (image.uri != nullptr)
            {
                type = image.uri;
            }
            if (type.starts_with("image/png") || type.starts_with("data:image/png") || EndsWithIgnoringCase(type, ".png"))
            {
                return "png";
            }
            if (type.starts_with("image/jpeg") || type.starts_with("data:image/jpeg") ||
                EndsWithIgnoringCase(type, ".jpg") || EndsWithIgnoringCase(type, ".jpeg"))
            {
                return "jpg";
            }
            return {};
        }

        //! 素材のテクスチャが指す画像を書き出すファイル名。画像が無いか読めない形式なら空
        std::string ImageFileName(const cgltf_data& model,
                                  const cgltf_texture_view& view,
                                  const std::string& prefix,
                                  const std::string& path)
        {
            if (view.texture == nullptr || view.texture->image == nullptr)
            {
                return {};
            }
            const cgltf_image& image = *view.texture->image;
            const std::string extension = ImageExtension(image);
            if (extension.empty())
            {
                NS_LOG_WARN("png か jpg でない画像を使えない: {}。テクスチャ無しにする", path);
                return {};
            }
            return prefix + "." + std::to_string(cgltf_image_index(&model, &image)) + "." + extension;
        }

        //! 色は glTF のまま線形で持つ。素材の無い primitive は白の素材にする
        MeshMaterial ReadMeshMaterial(const cgltf_data& model,
                                      const cgltf_material* source,
                                      const std::string& prefix,
                                      const std::string& path)
        {
            MeshMaterial material;
            if (source == nullptr)
            {
                material.name = "default";
                return material;
            }
            if (source->name != nullptr)
            {
                material.name = std::string{source->name}.substr(0, MAX_MESH_TEXT_LENGTH);
            }
            if (source->has_pbr_metallic_roughness)
            {
                const cgltf_pbr_metallic_roughness& pbr = source->pbr_metallic_roughness;
                material.baseColor = {pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2]};
                // glTF の決まりで、混ぜ方が BLEND の時だけ透明度を使う。OPAQUE は透明度を捨て、
                // MASK は切り捨ての閾値を .mesh に持たないので不透明として描く
                if (source->alpha_mode == cgltf_alpha_mode_blend)
                {
                    material.baseAlpha = pbr.base_color_factor[3];
                }
                else if (source->alpha_mode == cgltf_alpha_mode_mask)
                {
                    NS_LOG_WARN("素材 {} の MASK は読まず、不透明で描く: {}", material.name, path);
                }
                material.baseColorTexture = ImageFileName(model, pbr.base_color_texture, prefix, path);
            }
            float strength = 1.0f;
            if (source->has_emissive_strength)
            {
                strength = source->emissive_strength.emissive_strength;
            }
            material.emissive = {source->emissive_factor[0] * strength,
                                 source->emissive_factor[1] * strength,
                                 source->emissive_factor[2] * strength};
            material.normalTexture = ImageFileName(model, source->normal_texture, prefix, path);
            return material;
        }

        //! 1 つの素材の primitive を積んだ後に、増えた添字を範囲として足す。三角形が増えなければ素材も足さない
        template <typename Geometry>
        void AddSubMesh(Geometry& geometry, std::size_t indexStart, MeshMaterial material)
        {
            const std::size_t indexCount = geometry.indices.size() - indexStart;
            if (indexCount == 0)
            {
                return;
            }
            geometry.subMeshes.push_back({static_cast<uint32>(indexStart),
                                          static_cast<uint32>(indexCount),
                                          static_cast<uint32>(geometry.materials.size())});
            geometry.materials.push_back(std::move(material));
        }

        // POSITION 必須、三角形以外は呼出元で弾き済み
        void AppendPrimitive(const cgltf_primitive& prim,
                             const Float4x4& world,
                             const std::string& path,
                             MeshGeometry& geom)
        {
            const cgltf_accessor* posAcc = FindAttribute(prim, cgltf_attribute_type_position, 0);
            if (posAcc == nullptr)
            {
                return;
            }
            const cgltf_accessor* uvAcc = FindAttribute(prim, cgltf_attribute_type_texcoord, 0);
            const cgltf_accessor* normalAcc = FindAttribute(prim, cgltf_attribute_type_normal, 0);

            const auto& m = world.m;
            const auto normalMatrix = ComputeNormalMatrix(world);

            const uint32 baseVertex = static_cast<uint32>(geom.vertices.size());
            const cgltf_size vertexCount = posAcc->count;

            std::vector<Float3> computedNormals;
            if (normalAcc == nullptr)
            {
                NS_LOG_WARN("NORMAL が無い: {}。面法線から作る", path);
                computedNormals = ComputeSmoothNormals(prim, *posAcc, vertexCount);
            }

            geom.vertices.reserve(geom.vertices.size() + vertexCount);
            for (cgltf_size i = 0; i < vertexCount; ++i)
            {
                const Float3 p = ReadFloat3(*posAcc, i);
                const float wx = m[0][0] * p.x + m[1][0] * p.y + m[2][0] * p.z + m[3][0];
                const float wy = m[0][1] * p.x + m[1][1] * p.y + m[2][1] * p.z + m[3][1];
                const float wz = m[0][2] * p.x + m[1][2] * p.y + m[2][2] * p.z + m[3][2];

                StaticVertex v{};
                v.position = MirrorZ(Float3{wx, wy, wz});
                v.uv = ReadVertexUv(uvAcc, i);

                const Float3 n = ReadVertexNormalRightHanded(normalAcc, computedNormals, i);
                Vector3 normal{Dot(normalMatrix[0], n), Dot(normalMatrix[1], n), -Dot(normalMatrix[2], n)};
                normal.Normalize();
                v.normal = normal.ToFloat3();

                geom.vertices.push_back(v);
            }

            // 読み込みの時に箱を求め、D3DStaticMesh が頂点をもう一度全部見るのを省く
            if (vertexCount > 0)
            {
                const AABB primBox =
                    AABBFromPositions(&geom.vertices[baseVertex].position, vertexCount, sizeof(StaticVertex));
                if (!geom.hasBounds)
                {
                    geom.bounds = primBox;
                    geom.hasBounds = true;
                }
                else
                {
                    AABB::CreateMerged(geom.bounds, geom.bounds, primBox);
                }
            }

            AppendIndicesLeftHanded(prim, baseVertex, vertexCount, geom.indices);
        }

        // 三角形で、Draco で圧縮されていない primitive だけを読む
        bool AcceptsPrimitive(const cgltf_primitive& prim, const std::string& path)
        {
            if (prim.type != cgltf_primitive_type_triangles)
            {
                NS_LOG_ERROR("三角形でない primitive を読めない: {} ({})。飛ばす", path, static_cast<int>(prim.type));
                return false;
            }
            if (prim.has_draco_mesh_compression)
            {
                NS_LOG_ERROR("Draco 圧縮の primitive を読めない: {}。飛ばす", path);
                return false;
            }
            return true;
        }

        void CollectMeshPrimitives(const cgltf_mesh& mesh,
                                   const Float4x4& world,
                                   const std::string& path,
                                   std::vector<PrimitiveEntry>& outEntries)
        {
            for (cgltf_size p = 0; p < mesh.primitives_count; ++p)
            {
                const cgltf_primitive& prim = mesh.primitives[p];
                if (!AcceptsPrimitive(prim, path))
                {
                    continue;
                }
                outEntries.push_back({&prim, world});
            }
        }
    }

    MeshGeometry ParseGltfMesh(const GltfFileDesc& file)
    {
        const std::string path{file.name};
        MeshGeometry geom;

        CgltfGuard guard;
        if (!OpenGltf(file, guard))
        {
            return geom;
        }

        const cgltf_data& model = *guard.data;
        if (RequiresDraco(model))
        {
            NS_LOG_ERROR("Draco 圧縮の glTF を読めない: {}", path);
            return geom;
        }

        bool anyNodeMesh = false;
        std::vector<PrimitiveEntry> entries;
        for (cgltf_size n = 0; n < model.nodes_count; ++n)
        {
            const cgltf_node& node = model.nodes[n];
            if (node.mesh == nullptr)
            {
                continue;
            }
            anyNodeMesh = true;
            float world[16];
            cgltf_node_transform_world(&node, world);
            CollectMeshPrimitives(*node.mesh, ReadColumnMajorMatrix(world), path, entries);
        }

        if (!anyNodeMesh)
        {
            constexpr Float4x4 identity = Matrix::Identity.ToFloat4x4();
            for (cgltf_size m = 0; m < model.meshes_count; ++m)
            {
                CollectMeshPrimitives(model.meshes[m], identity, path, entries);
            }
        }

        // 素材ごとに 1 回の描画で済むよう、同じ素材の三角形を一続きの添字に並べる
        const std::string prefix = ImageFilePrefix(file);
        for (const std::vector<PrimitiveEntry>& group : GroupByMaterial(entries))
        {
            const std::size_t indexStart = geom.indices.size();
            for (const PrimitiveEntry& entry : group)
            {
                AppendPrimitive(*entry.primitive, entry.world, path, geom);
            }
            AddSubMesh(geom, indexStart, ReadMeshMaterial(model, group.front().primitive->material, prefix, path));
        }

        if (geom.vertices.empty())
        {
            NS_LOG_ERROR("三角形を 1 つも読めない: {}", path);
        }

        return geom;
    }

    namespace
    {
        // 画像の中身は bufferView・data URI・外部ファイルのどれかにある
        std::optional<std::vector<std::byte>> ReadImageBytes(const GltfFileDesc& file, const cgltf_image& image)
        {
            if (image.buffer_view != nullptr)
            {
                const uint8_t* data = cgltf_buffer_view_data(image.buffer_view);
                if (data == nullptr)
                {
                    return std::nullopt;
                }
                const std::byte* begin = reinterpret_cast<const std::byte*>(data);
                return std::vector<std::byte>(begin, begin + image.buffer_view->size);
            }
            if (image.uri == nullptr)
            {
                return std::nullopt;
            }
            const std::string_view uri = image.uri;
            if (uri.starts_with("data:"))
            {
                const std::size_t comma = uri.find(";base64,");
                if (comma == std::string_view::npos)
                {
                    return std::nullopt;
                }
                const std::string base64{uri.substr(comma + 8)};
                std::size_t padding = 0;
                while (padding < 2 && padding < base64.size() && base64[base64.size() - 1 - padding] == '=')
                {
                    ++padding;
                }
                const std::size_t size = base64.size() / 4 * 3 - padding;
                cgltf_options options{};
                void* decoded = nullptr;
                if (size == 0 || cgltf_load_buffer_base64(&options, size, base64.c_str(), &decoded) != cgltf_result_success)
                {
                    return std::nullopt;
                }
                const std::byte* begin = static_cast<const std::byte*>(decoded);
                std::vector<std::byte> bytes(begin, begin + size);
                std::free(decoded);
                return bytes;
            }
            if (!file.readFile)
            {
                return std::nullopt;
            }
            std::string decodedUri{uri};
            decodedUri.resize(cgltf_decode_uri(decodedUri.data()));
            std::string fullPath{file.baseDirectory};
            if (!fullPath.empty() && fullPath.back() != '/' && fullPath.back() != '\\')
            {
                fullPath += "/";
            }
            fullPath += decodedUri;
            return file.readFile(fullPath);
        }
    }

    std::vector<GltfImage> ParseGltfImages(const GltfFileDesc& file, std::vector<MeshMaterial>& materials)
    {
        const std::string path{file.name};
        // 読めない画像を指す素材は、テクスチャ無しにして形の変換を続ける
        const auto dropTexture = [&materials](const std::string& fileName) {
            for (MeshMaterial& material : materials)
            {
                if (material.baseColorTexture == fileName)
                {
                    material.baseColorTexture.clear();
                }
                if (material.normalTexture == fileName)
                {
                    material.normalTexture.clear();
                }
            }
        };
        std::vector<GltfImage> images;
        CgltfGuard guard;
        if (!OpenGltf(file, guard))
        {
            for (MeshMaterial& material : materials)
            {
                material.baseColorTexture.clear();
                material.normalTexture.clear();
            }
            return images;
        }
        const cgltf_data& model = *guard.data;
        const std::string prefix = ImageFilePrefix(file);
        // 形の素材が指す画像だけを、番号の順に 1 回ずつ取り出す。使わない素材の画像は読まない
        for (cgltf_size i = 0; i < model.images_count; ++i)
        {
            const cgltf_image& image = model.images[i];
            const std::string extension = ImageExtension(image);
            if (extension.empty())
            {
                continue;
            }
            const std::string fileName = prefix + "." + std::to_string(i) + "." + extension;
            const bool used = std::ranges::any_of(materials, [&fileName](const MeshMaterial& material) {
                return material.baseColorTexture == fileName || material.normalTexture == fileName;
            });
            if (!used)
            {
                continue;
            }
            std::optional<std::vector<std::byte>> bytes = ReadImageBytes(file, image);
            if (!bytes || bytes->empty())
            {
                NS_LOG_WARN("glTF の画像 {} を読めない: {}。この画像を使う素材はテクスチャ無しにする", i, path);
                dropTexture(fileName);
                continue;
            }
            images.push_back({fileName, std::move(*bytes)});
        }
        return images;
    }

    namespace
    {
        int FindJointIndex(const cgltf_skin& skin, const cgltf_node* node)
        {
            if (node == nullptr)
            {
                return -1;
            }
            for (cgltf_size i = 0; i < skin.joints_count; ++i)
            {
                if (skin.joints[i] == node)
                {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        Anim::BonePose ReadJointLocalPose(const cgltf_node& node)
        {
            Anim::BonePose pose;
            if (node.has_matrix)
            {
                Vector3 scale;
                Quaternion rotation;
                Vector3 translation;
                const Matrix local{ReadColumnMajorMatrix(node.matrix)};
                (void)local.Decompose(scale, rotation, translation);
                pose.translation = MirrorZ(translation);
                pose.rotation = MirrorQuaternionZ(rotation);
                pose.scale = scale;
            }
            else
            {
                if (node.has_translation)
                {
                    pose.translation = Vector3{node.translation[0], node.translation[1], node.translation[2]};
                }
                if (node.has_rotation)
                {
                    pose.rotation =
                        Quaternion{node.rotation[0], node.rotation[1], node.rotation[2], node.rotation[3]};
                }
                if (node.has_scale)
                {
                    pose.scale = Vector3{node.scale[0], node.scale[1], node.scale[2]};
                }
                pose.translation = MirrorZ(pose.translation);
                pose.rotation = MirrorQuaternionZ(pose.rotation);
            }
            return pose;
        }

        // 関節が 0・MAX_BONES 超え・inverse bind が無いか関節と数が違う skin は、ログを出して false
        bool BuildSkeletonBones(const cgltf_skin& skin, const std::string& path, std::vector<Anim::Bone>& outBones)
        {
            if (skin.joints_count == 0)
            {
                NS_LOG_ERROR("joint の無い skin を読めない: {}", path);
                return false;
            }
            if (skin.joints_count > MAX_BONES)
            {
                NS_LOG_ERROR("骨の数 {} が上限 {} を超える: {}", skin.joints_count, MAX_BONES, path);
                return false;
            }
            if (skin.inverse_bind_matrices == nullptr)
            {
                NS_LOG_ERROR("inverse bind 行列が無い: {}", path);
                return false;
            }
            if (skin.inverse_bind_matrices->count != skin.joints_count)
            {
                NS_LOG_ERROR("inverse bind 数 {} が joint 数 {} と違う: {}",
                             skin.inverse_bind_matrices->count,
                             skin.joints_count,
                             path);
                return false;
            }

            outBones.resize(skin.joints_count);
            for (cgltf_size i = 0; i < skin.joints_count; ++i)
            {
                const cgltf_node* jointNode = skin.joints[i];
                Anim::Bone& bone = outBones[i];
                const cgltf_node* parentNode = nullptr;
                if (jointNode != nullptr)
                {
                    parentNode = jointNode->parent;
                }
                bone.parentIndex = FindJointIndex(skin, parentNode);
                float ibm[16] = {};
                cgltf_accessor_read_float(skin.inverse_bind_matrices, i, ibm, 16);
                bone.inverseBind = ConjugateZMatrix(Matrix{ReadColumnMajorMatrix(ibm)}).ToFloat4x4();
                if (jointNode != nullptr)
                {
                    bone.bindLocal = ReadJointLocalPose(*jointNode);
                    if (jointNode->name != nullptr)
                    {
                        bone.name = jointNode->name;
                    }
                }
            }
            return true;
        }

        // 骨の局所姿勢の連なりはルートの関節で止まるので、ルートの関節の親の世界変換を骨格全体の変換として左手系で返す
        Matrix ComputeSkeletonRootTransform(const cgltf_skin& skin)
        {
            for (cgltf_size i = 0; i < skin.joints_count; ++i)
            {
                const cgltf_node* jointNode = skin.joints[i];
                if (jointNode == nullptr || FindJointIndex(skin, jointNode->parent) != -1)
                {
                    continue;
                }
                const cgltf_node* armature = jointNode->parent;
                if (armature == nullptr)
                {
                    return Matrix::Identity;
                }
                float world[16];
                cgltf_node_transform_world(armature, world);
                return ConjugateZMatrix(Matrix{ReadColumnMajorMatrix(world)});
            }
            return Matrix::Identity;
        }

        //! normal に直交する向きを 1 つ返す。u・v から接線を決められない頂点に使う
        [[nodiscard]] Vector3 AnyPerpendicular(const Vector3& normal)
        {
            Vector3 axis{1.0f, 0.0f, 0.0f};
            if (std::abs(normal.x) > 0.9f)
            {
                axis = Vector3{0.0f, 1.0f, 0.0f};
            }
            Vector3 perpendicular = axis - normal * normal.Dot(axis);
            perpendicular.Normalize();
            return perpendicular;
        }

        // TANGENT が無い形では、三角形ごとの u と v の増える向きを頂点へ足して、右手系 (Z を反転する前) の接線を作る。
        // w は glTF の決まりで cross(normal, 接線) * w が法線テクスチャの緑の向き、つまり画像の上 (v の減る向き)
        // になる符号。Z の反転は呼び出し元で読んだ TANGENT と同じに行う
        std::vector<Float4> ComputeTangents(const cgltf_primitive& prim,
                                            const cgltf_accessor& posAcc,
                                            const cgltf_accessor* uvAcc,
                                            const std::vector<Float3>& normals)
        {
            const cgltf_size vertexCount = posAcc.count;
            std::vector<Vector3> uDirections(vertexCount, Vector3{});
            std::vector<Vector3> vDirections(vertexCount, Vector3{});
            cgltf_size count = vertexCount;
            if (prim.indices != nullptr)
            {
                count = prim.indices->count;
            }
            for (cgltf_size t = 0; uvAcc != nullptr && t + 2 < count; t += 3)
            {
                cgltf_size corner[3] = {t, t + 1, t + 2};
                if (prim.indices != nullptr)
                {
                    for (cgltf_size& index : corner)
                    {
                        index = cgltf_accessor_read_index(prim.indices, index);
                    }
                }
                if (corner[0] >= vertexCount || corner[1] >= vertexCount || corner[2] >= vertexCount)
                {
                    continue;
                }
                const Vector3 p0{ReadFloat3(posAcc, corner[0])};
                const Vector3 edge1 = Vector3{ReadFloat3(posAcc, corner[1])} - p0;
                const Vector3 edge2 = Vector3{ReadFloat3(posAcc, corner[2])} - p0;
                const Float2 uv0 = ReadVertexUv(uvAcc, corner[0]);
                const Float2 uv1 = ReadVertexUv(uvAcc, corner[1]);
                const Float2 uv2 = ReadVertexUv(uvAcc, corner[2]);
                const float du1 = uv1.x - uv0.x;
                const float dv1 = uv1.y - uv0.y;
                const float du2 = uv2.x - uv0.x;
                const float dv2 = uv2.y - uv0.y;
                const float determinant = du1 * dv2 - du2 * dv1;
                if (std::abs(determinant) < 1e-12f)
                {
                    continue;
                }
                const float inverse = 1.0f / determinant;
                const Vector3 uDirection = (edge1 * dv2 - edge2 * dv1) * inverse;
                const Vector3 vDirection = (edge2 * du1 - edge1 * du2) * inverse;
                for (const cgltf_size index : corner)
                {
                    uDirections[index] += uDirection;
                    vDirections[index] += vDirection;
                }
            }

            std::vector<Float4> tangents(vertexCount);
            for (cgltf_size i = 0; i < vertexCount; ++i)
            {
                Vector3 normal{normals[i]};
                normal.Normalize();
                Vector3 tangent = uDirections[i] - normal * normal.Dot(uDirections[i]);
                if (tangent.LengthSquared() < 1e-12f)
                {
                    tangent = AnyPerpendicular(normal);
                }
                tangent.Normalize();
                float handedness = 1.0f;
                if (normal.Cross(tangent).Dot(-vDirections[i]) < 0.0f)
                {
                    handedness = -1.0f;
                }
                tangents[i] = {tangent.x, tangent.y, tangent.z, handedness};
            }
            return tangents;
        }

        //! 読んだ TANGENT が法線テクスチャの基底に使えるか。長さ 0・非数・法線と平行な物は、
        //! シェーダーで正規化すると非数になり、光のにじみで周りへ広がるので使わない
        [[nodiscard]] bool IsUsableTangent(const Float4& tangent, const Float3& normal)
        {
            if (!std::isfinite(tangent.x) || !std::isfinite(tangent.y) || !std::isfinite(tangent.z) ||
                !std::isfinite(tangent.w))
            {
                return false;
            }
            Vector3 n{normal};
            n.Normalize();
            const Vector3 direction{tangent.x, tangent.y, tangent.z};
            const Vector3 across = direction - n * n.Dot(direction);
            return direction.LengthSquared() > 1e-12f && across.LengthSquared() > 1e-6f * direction.LengthSquared();
        }

        //! 右手系の接線を左手系へ。xyz は位置と同じく Z を反転し、反転で基底の向きが裏返るので w も反転する
        [[nodiscard]] Float4 MirrorTangentZ(const Float4& tangent)
        {
            Vector3 direction{tangent.x, tangent.y, -tangent.z};
            direction.Normalize();
            float handedness = -1.0f;
            if (tangent.w < 0.0f)
            {
                handedness = 1.0f;
            }
            return {direction.x, direction.y, direction.z, handedness};
        }

        bool AppendSkinnedPrimitive(const cgltf_primitive& prim,
                                    cgltf_size jointsCount,
                                    const std::string& path,
                                    std::vector<SkinnedVertex>& vertices,
                                    std::vector<uint32>& indices)
        {
            const cgltf_accessor* posAcc = FindAttribute(prim, cgltf_attribute_type_position, 0);
            if (posAcc == nullptr)
            {
                NS_LOG_ERROR("POSITION が無い: {}", path);
                return false;
            }
            const cgltf_accessor* uvAcc = FindAttribute(prim, cgltf_attribute_type_texcoord, 0);
            const cgltf_accessor* normalAcc = FindAttribute(prim, cgltf_attribute_type_normal, 0);
            const cgltf_accessor* jointsAcc = FindAttribute(prim, cgltf_attribute_type_joints, 0);
            const cgltf_accessor* weightsAcc = FindAttribute(prim, cgltf_attribute_type_weights, 0);
            if (jointsAcc == nullptr || weightsAcc == nullptr)
            {
                NS_LOG_ERROR("JOINTS_0 か WEIGHTS_0 が無い: {}", path);
                return false;
            }

            const uint32 baseVertex = static_cast<uint32>(vertices.size());
            const cgltf_size vertexCount = posAcc->count;

            std::vector<Float3> computedNormals;
            if (normalAcc == nullptr)
            {
                NS_LOG_WARN("NORMAL が無い: {}。面法線から作る", path);
                computedNormals = ComputeSmoothNormals(prim, *posAcc, vertexCount);
            }

            // 読んだ TANGENT が長さ 0 か法線と平行な頂点にも使うので、TANGENT があっても作っておく
            const cgltf_accessor* tangentAcc = FindAttribute(prim, cgltf_attribute_type_tangent, 0);
            std::vector<Float4> computedTangents;
            {
                std::vector<Float3> normals(vertexCount);
                for (cgltf_size i = 0; i < vertexCount; ++i)
                {
                    normals[i] = ReadVertexNormalRightHanded(normalAcc, computedNormals, i);
                }
                computedTangents = ComputeTangents(prim, *posAcc, uvAcc, normals);
            }
            std::size_t replacedTangents = 0;

            vertices.reserve(vertices.size() + vertexCount);
            for (cgltf_size i = 0; i < vertexCount; ++i)
            {
                SkinnedVertex v{};
                v.position = MirrorZ(ReadFloat3(*posAcc, i));
                v.uv = ReadVertexUv(uvAcc, i);

                Vector3 normal{MirrorZ(ReadVertexNormalRightHanded(normalAcc, computedNormals, i))};
                normal.Normalize();
                v.normal = normal.ToFloat3();

                Float4 tangent = computedTangents[i];
                if (tangentAcc != nullptr)
                {
                    Float4 read{};
                    cgltf_accessor_read_float(tangentAcc, i, &read.x, 4);
                    if (IsUsableTangent(read, ReadVertexNormalRightHanded(normalAcc, computedNormals, i)))
                    {
                        tangent = read;
                    }
                    else
                    {
                        ++replacedTangents;
                    }
                }
                v.tangent = MirrorTangentZ(tangent);

                std::array<uint32, 4> joints{};
                cgltf_accessor_read_uint(jointsAcc, i, joints.data(), 4);
                std::array<float, 4> weights{};
                cgltf_accessor_read_float(weightsAcc, i, weights.data(), 4);
                for (int k = 0; k < 4; ++k)
                {
                    // 重み 0 の枠は index を 0 にして GPU の範囲外参照を避ける
                    if (weights[k] == 0.0f)
                    {
                        joints[k] = 0u;
                    }
                    else if (joints[k] >= jointsCount)
                    {
                        NS_LOG_ERROR("joint index {} が joint 数 {} 以上: {}", joints[k], jointsCount, path);
                        return false;
                    }
                }
                v.weights = {weights[0], weights[1], weights[2], weights[3]};
                NormalizeJointWeights(joints, v.weights);
                std::copy(joints.begin(), joints.end(), v.joints);

                vertices.push_back(v);
            }
            if (replacedTangents > 0)
            {
                NS_LOG_WARN("使えない TANGENT {} 個を u・v から作った接線に替えた: {}", replacedTangents, path);
            }

            AppendIndicesLeftHanded(prim, baseVertex, vertexCount, indices);
            return true;
        }

        Anim::Interpolation MapInterpolation(cgltf_interpolation_type type) noexcept
        {
            if (type == cgltf_interpolation_type_step)
            {
                return Anim::Interpolation::Step;
            }
            if (type == cgltf_interpolation_type_cubic_spline)
            {
                return Anim::Interpolation::CubicSpline;
            }
            return Anim::Interpolation::Linear;
        }

        [[nodiscard]] Float4 ReadAnimationRotation(const cgltf_accessor& accessor, cgltf_size index,
                                                    float fallbackW) noexcept
        {
            float q[4] = {0.0f, 0.0f, 0.0f, fallbackW};
            cgltf_accessor_read_float(&accessor, index, q, 4);
            return MirrorQuaternionZ(Float4{q[0], q[1], q[2], q[3]});
        }

        // 位置・回転・拡縮の channel は同じ骨の 1 本のトラックへまとめる
        Anim::BoneTrack& FindOrAddTrack(std::vector<Anim::BoneTrack>& tracks, const std::string& boneName)
        {
            for (Anim::BoneTrack& track : tracks)
            {
                if (track.boneName == boneName)
                {
                    return track;
                }
            }
            tracks.push_back(Anim::BoneTrack{});
            tracks.back().boneName = boneName;
            return tracks.back();
        }

        // animation channel/sampler を AnimClip へ変換
        template <class ResolveBone>
        void ParseAnimations(const cgltf_data& model,
                             ResolveBone resolveBone,
                             const std::vector<Anim::Bone>& bones,
                             const std::string& path,
                             std::vector<Anim::AnimClip>& outClips)
        {
            for (cgltf_size a = 0; a < model.animations_count; ++a)
            {
                const cgltf_animation& anim = model.animations[a];
                Anim::AnimClip clip;
                if (anim.name != nullptr)
                {
                    clip.name = anim.name;
                }
                float duration = 0.0f;
                std::vector<Anim::BoneTrack> tracks;

                for (cgltf_size c = 0; c < anim.channels_count; ++c)
                {
                    const cgltf_animation_channel& channel = anim.channels[c];
                    if (channel.target_node == nullptr || channel.sampler == nullptr)
                    {
                        NS_LOG_WARN("channel の target か sampler が無い: {}。飛ばす", path);
                        continue;
                    }
                    if (channel.target_path == cgltf_animation_path_type_weights)
                    {
                        NS_LOG_WARN("weights の channel を読めない: {}。飛ばす", path);
                        continue;
                    }
                    const int boneIndex = resolveBone(channel.target_node);
                    if (boneIndex < 0 || static_cast<std::size_t>(boneIndex) >= bones.size())
                    {
                        NS_LOG_WARN("channel の target が骨でない: {}。飛ばす", path);
                        continue;
                    }

                    const cgltf_animation_sampler& sampler = *channel.sampler;
                    if (sampler.input == nullptr || sampler.output == nullptr || sampler.input->count == 0)
                    {
                        continue;
                    }

                    const cgltf_size keyCount = sampler.input->count;

                    // glTF の仕様では CUBICSPLINE の出力が 1 キーに inTangent・value・outTangent の 3 つ組になる
                    const Anim::Interpolation interp = MapInterpolation(sampler.interpolation);
                    const bool cubic = interp == Anim::Interpolation::CubicSpline;
                    const cgltf_size stride = cubic ? 3 : 1;
                    const cgltf_size valueOffset = cubic ? 1 : 0;
                    if (sampler.output->count / stride != keyCount || sampler.output->count % stride != 0)
                    {
                        NS_LOG_WARN("入出力のキー数が合わない: {}。飛ばす", path);
                        continue;
                    }

                    std::vector<float> times(keyCount, 0.0f);
                    for (cgltf_size i = 0; i < keyCount; ++i)
                    {
                        cgltf_accessor_read_float(sampler.input, i, &times[i], 1);
                    }
                    if (!std::ranges::is_sorted(times) ||
                        !std::ranges::all_of(times, [](float time) { return std::isfinite(time) && time >= 0.0f; }))
                    {
                        NS_LOG_WARN("キーの時刻が正しくない: {}。飛ばす", path);
                        continue;
                    }
                    duration = std::max(duration, times.back());

                    Anim::BoneTrack& track = FindOrAddTrack(tracks, bones[static_cast<std::size_t>(boneIndex)].name);
                    if (channel.target_path == cgltf_animation_path_type_translation)
                    {
                        track.positionTimes = times;
                        track.positionInterp = interp;
                        track.positionValues.resize(keyCount);
                        track.positionTangents.resize(cubic ? keyCount * 2 : 0);
                        for (cgltf_size i = 0; i < keyCount; ++i)
                        {
                            const Float3 value = ReadFloat3(*sampler.output, i * stride + valueOffset);
                            track.positionValues[i] = MirrorZ(value);
                            if (cubic)
                            {
                                track.positionTangents[2 * i] =
                                    MirrorZ(ReadFloat3(*sampler.output, i * stride));
                                track.positionTangents[2 * i + 1] =
                                    MirrorZ(ReadFloat3(*sampler.output, i * stride + 2));
                            }
                        }
                    }
                    else if (channel.target_path == cgltf_animation_path_type_rotation)
                    {
                        track.rotationTimes = times;
                        track.rotationInterp = interp;
                        track.rotationValues.resize(keyCount);
                        track.rotationTangents.resize(cubic ? keyCount * 2 : 0);
                        for (cgltf_size i = 0; i < keyCount; ++i)
                        {
                            track.rotationValues[i] = Quaternion{
                                ReadAnimationRotation(*sampler.output, i * stride + valueOffset, 1.0f)};
                            if (cubic)
                            {
                                track.rotationTangents[2 * i] =
                                    ReadAnimationRotation(*sampler.output, i * stride, 0.0f);
                                track.rotationTangents[2 * i + 1] =
                                    ReadAnimationRotation(*sampler.output, i * stride + 2, 0.0f);
                            }
                        }
                    }
                    else if (channel.target_path == cgltf_animation_path_type_scale)
                    {
                        track.scaleTimes = times;
                        track.scaleInterp = interp;
                        track.scaleValues.resize(keyCount);
                        track.scaleTangents.resize(cubic ? keyCount * 2 : 0);
                        for (cgltf_size i = 0; i < keyCount; ++i)
                        {
                            track.scaleValues[i] =
                                ReadFloat3(*sampler.output, i * stride + valueOffset, {1.0f, 1.0f, 1.0f});
                            if (cubic)
                            {
                                track.scaleTangents[2 * i] = ReadFloat3(*sampler.output, i * stride);
                                track.scaleTangents[2 * i + 1] = ReadFloat3(*sampler.output, i * stride + 2);
                            }
                        }
                    }
                }
                clip.duration = duration;
                clip.tracks = std::move(tracks);
                if (clip.IsValid())
                {
                    outClips.push_back(std::move(clip));
                }
            }
        }

        bool BuildSourceSkeleton(const cgltf_data& model,
                                 const std::string& path,
                                 std::vector<Anim::Bone>& outBones,
                                 std::unordered_map<const cgltf_node*, int>& outNodeToBone)
        {
            std::unordered_set<const cgltf_node*> animated;
            for (cgltf_size a = 0; a < model.animations_count; ++a)
            {
                const cgltf_animation& anim = model.animations[a];
                for (cgltf_size c = 0; c < anim.channels_count; ++c)
                {
                    if (anim.channels[c].target_node != nullptr)
                    {
                        animated.insert(anim.channels[c].target_node);
                    }
                }
            }
            if (animated.empty())
            {
                NS_LOG_ERROR("animation の対象の node が無い: {}", path);
                return false;
            }

            // global 計算に階層が要るため対象 node とその全祖先を骨格に含める
            std::unordered_set<const cgltf_node*> included;
            for (const cgltf_node* node : animated)
            {
                for (const cgltf_node* p = node; p != nullptr; p = p->parent)
                {
                    included.insert(p);
                }
            }

            outBones.clear();
            outNodeToBone.clear();
            // 骨は親が子より前に並ぶ約束なので、ルートから深さ優先で積む
            std::function<void(const cgltf_node*)> visit = [&](const cgltf_node* node) {
                const int index = static_cast<int>(outBones.size());
                outNodeToBone.emplace(node, index);
                Anim::Bone bone;
                const cgltf_node* parent = node->parent;
                if (parent != nullptr && included.count(parent) != 0)
                {
                    bone.parentIndex = outNodeToBone.at(parent);
                }
                else
                {
                    bone.parentIndex = -1;
                }
                bone.bindLocal = ReadJointLocalPose(*node);
                if (node->name != nullptr)
                {
                    bone.name = node->name;
                }
                outBones.push_back(std::move(bone));
                for (cgltf_size i = 0; i < node->children_count; ++i)
                {
                    if (included.count(node->children[i]) != 0)
                    {
                        visit(node->children[i]);
                    }
                }
            };

            for (cgltf_size n = 0; n < model.nodes_count; ++n)
            {
                const cgltf_node* node = &model.nodes[n];
                if (included.count(node) == 0)
                {
                    continue;
                }
                const bool isRoot = (node->parent == nullptr) || (included.count(node->parent) == 0);
                if (!isRoot)
                {
                    continue;
                }
                visit(node);
            }

            if (outBones.empty())
            {
                NS_LOG_ERROR("animation の対象の node が無い: {}", path);
                return false;
            }
            if (outBones.size() > MAX_BONES)
            {
                NS_LOG_ERROR("骨の数 {} が上限 {} を超える: {}", outBones.size(), MAX_BONES, path);
                return false;
            }
            return true;
        }

        const cgltf_node* FindSkinnedMeshNode(const cgltf_data& model) noexcept
        {
            for (cgltf_size n = 0; n < model.nodes_count; ++n)
            {
                const cgltf_node& node = model.nodes[n];
                if (node.mesh != nullptr && node.skin != nullptr)
                {
                    return &node;
                }
            }
            return nullptr;
        }
    }

    bool HasGltfSkin(const GltfFileDesc& file)
    {
        const auto contents = InspectGltf(file);
        return contents && contents->hasSkin;
    }

    std::optional<GltfContents> InspectGltf(const GltfFileDesc& file)
    {
        // スキンの有無は JSON の node だけで分かるので、バッファを読まずに見る
        cgltf_options options{};
        CgltfGuard guard;
        if (cgltf_parse(&options, file.bytes.data(), file.bytes.size(), &guard.data) != cgltf_result_success)
        {
            return std::nullopt;
        }
        return GltfContents{guard.data->meshes_count != 0,
                            FindSkinnedMeshNode(*guard.data) != nullptr,
                            guard.data->animations_count != 0};
    }

    std::pair<SkinnedMeshGeometry, Anim::Skeleton> ParseGltfSkinnedMesh(const GltfFileDesc& file)
    {
        const std::string path{file.name};
        std::pair<SkinnedMeshGeometry, Anim::Skeleton> data;

        CgltfGuard guard;
        if (!OpenGltf(file, guard))
        {
            return data;
        }

        const cgltf_data& model = *guard.data;
        if (RequiresDraco(model))
        {
            NS_LOG_ERROR("Draco 圧縮の glTF を読めない: {}", path);
            return data;
        }

        const cgltf_node* skinnedNode = FindSkinnedMeshNode(model);
        if (skinnedNode == nullptr)
        {
            NS_LOG_ERROR("skin 付きの mesh node が無い: {}", path);
            return data;
        }

        const cgltf_skin& skin = *skinnedNode->skin;

        std::vector<Anim::Bone> bones;
        if (!BuildSkeletonBones(skin, path, bones))
        {
            return data;
        }

        // 同一 skin を共有する全 mesh node を連結する。スキンの頂点は node の変換を使わない
        std::vector<PrimitiveEntry> entries;
        for (cgltf_size n = 0; n < model.nodes_count; ++n)
        {
            const cgltf_node& node = model.nodes[n];
            if (node.mesh == nullptr || node.skin != &skin)
            {
                continue;
            }
            CollectMeshPrimitives(*node.mesh, Float4x4{}, path, entries);
        }

        // 素材ごとに 1 回の描画で済むよう、同じ素材の三角形を一続きの添字に並べる
        const std::string prefix = ImageFilePrefix(file);
        SkinnedMeshGeometry geometry;
        for (const std::vector<PrimitiveEntry>& group : GroupByMaterial(entries))
        {
            const std::size_t indexStart = geometry.indices.size();
            for (const PrimitiveEntry& entry : group)
            {
                if (!AppendSkinnedPrimitive(
                        *entry.primitive, skin.joints_count, path, geometry.vertices, geometry.indices))
                {
                    return data;
                }
            }
            AddSubMesh(geometry, indexStart, ReadMeshMaterial(model, group.front().primitive->material, prefix, path));
        }
        std::vector<SkinnedVertex>& vertices = geometry.vertices;

        if (vertices.empty())
        {
            NS_LOG_ERROR("skin の三角形を 1 つも読めない: {}", path);
            return data;
        }

        const std::vector<uint32> remap = TopologicalSortBones(bones);
        for (SkinnedVertex& v : vertices)
        {
            for (int k = 0; k < 4; ++k)
            {
                v.joints[k] = remap[v.joints[k]];
            }
        }

        data.first = std::move(geometry);
        data.second = Anim::Skeleton(std::move(bones));
        data.second.SetRootTransform(ComputeSkeletonRootTransform(skin));
        return data;
    }

    AnimSource ParseGltfAnimationSource(const GltfFileDesc& file)
    {
        const std::string path{file.name};
        AnimSource source;

        CgltfGuard guard;
        if (!OpenGltf(file, guard))
        {
            return source;
        }

        const cgltf_data& model = *guard.data;
        if (model.animations_count == 0)
        {
            NS_LOG_ERROR("animation が無い: {}", path);
            return source;
        }

        std::vector<Anim::Bone> bones;
        std::unordered_map<const cgltf_node*, int> nodeToBone;
        if (!BuildSourceSkeleton(model, path, bones, nodeToBone))
        {
            return source;
        }

        source.skeleton = Anim::Skeleton(std::move(bones));
        ParseAnimations(
            model,
            [&](const cgltf_node* node) -> int {
                const std::unordered_map<const cgltf_node*, int>::iterator it = nodeToBone.find(node);
                if (it == nodeToBone.end())
                {
                    return -1;
                }
                return it->second;
            },
            source.skeleton.Bones(),
            path,
            source.animations);
        return source;
    }
}

namespace NS
{
    namespace
    {
        class Writer
        {
        public:
            template <typename T>
            void Value(const T& value)
            {
                static_assert(std::is_trivially_copyable_v<T>);
                Append(std::as_bytes(std::span{&value, 1}));
            }

            template <typename T>
            void Array(std::span<const T> elements)
            {
                static_assert(std::is_trivially_copyable_v<T>);
                Value(static_cast<uint64>(elements.size()));
                Append(std::as_bytes(elements));
            }

            std::vector<std::byte> bytes;

        private:
            void Append(std::span<const std::byte> data)
            {
                if (!data.empty())
                {
                    bytes.insert(bytes.end(), data.begin(), data.end());
                }
            }
        };

        // 頂点と添字の後ろに、範囲と素材を続ける。並びは MeshGeometry.h の MODEL_ASSET_VERSION の説明と同じ
        template <typename Geometry>
        void WriteGeometry(Writer& writer, const Geometry& geometry)
        {
            writer.Array(std::span{geometry.vertices});
            writer.Array(std::span{geometry.indices});
            writer.Array(std::span{geometry.subMeshes});
            writer.Value(static_cast<uint64>(geometry.materials.size()));
            for (const MeshMaterial& material : geometry.materials)
            {
                writer.Array(std::span<const char>{material.name});
                writer.Value(material.baseColor);
                writer.Value(material.baseAlpha);
                writer.Value(material.emissive);
                writer.Array(std::span<const char>{material.baseColorTexture});
                writer.Array(std::span<const char>{material.normalTexture});
            }
        }

        void WriteSkeleton(Writer& writer, const Anim::Skeleton& skeleton)
        {
            writer.Value(static_cast<uint32>(skeleton.BoneCount()));
            writer.Value(skeleton.RootTransform().ToFloat4x4());
            for (const Anim::Bone& bone : skeleton.Bones())
            {
                writer.Array(std::span<const char>{bone.name});
                writer.Value(bone.parentIndex);
                writer.Value(bone.inverseBind);
                writer.Value(bone.bindLocal);
            }
        }

        void AddKeyTimes(std::vector<float>& times, std::span<const float> keys, Anim::Interpolation interpolation)
        {
            times.insert(times.end(), keys.begin(), keys.end());
            if (interpolation == Anim::Interpolation::Step)
            {
                // 段差の直前と切り替え時の値を、隣り合う時刻に置く。
                for (std::size_t i = 1; i < keys.size(); ++i)
                {
                    times.push_back(std::nextafter(keys[i], 0.0f));
                }
            }
        }

        std::vector<float> BakeTimes(const Anim::AnimClip& clip)
        {
            constexpr float sampleRate = 60.0f;
            if (!std::isfinite(clip.duration) || clip.duration <= 0.0f ||
                clip.duration >= static_cast<float>(MAX_ANIM_SAMPLES) / sampleRate)
            {
                return {};
            }
            std::vector<float> times{0.0f, clip.duration};
            const auto sampleCount = static_cast<std::size_t>(clip.duration * sampleRate);
            for (std::size_t i = 1; i <= sampleCount; ++i)
            {
                times.push_back(std::min(static_cast<float>(i) / sampleRate, clip.duration));
            }
            for (const Anim::BoneTrack& track : clip.tracks)
            {
                AddKeyTimes(times, track.positionTimes, track.positionInterp);
                AddKeyTimes(times, track.rotationTimes, track.rotationInterp);
                AddKeyTimes(times, track.scaleTimes, track.scaleInterp);
            }
            std::ranges::sort(times);
            times.erase(std::unique(times.begin(), times.end()), times.end());
            return times;
        }

        void WriteTrack(Writer& writer, const Anim::BoneTrack& track, std::span<const float> times)
        {
            writer.Array(std::span<const char>{track.boneName});
            uint8 channels = 0;
            if (!track.positionValues.empty())
            {
                channels |= Anim::POSITION_CHANNEL;
            }
            if (!track.rotationValues.empty())
            {
                channels |= Anim::ROTATION_CHANNEL;
            }
            if (!track.scaleValues.empty())
            {
                channels |= Anim::SCALE_CHANNEL;
            }
            writer.Value(channels);
            std::vector<Anim::BonePose> poses;
            poses.reserve(times.size());
            for (float time : times)
            {
                poses.push_back({
                    Anim::SampleVec3(track.positionTimes, track.positionValues, track.positionInterp, time, {},
                                     track.positionTangents),
                    Anim::SampleQuat(track.rotationTimes, track.rotationValues, track.rotationInterp, time, {},
                                     track.rotationTangents),
                    Anim::SampleVec3(track.scaleTimes, track.scaleValues, track.scaleInterp, time, Vector3::One,
                                     track.scaleTangents),
                });
            }
            writer.Array(std::span<const Anim::BonePose>{poses});
        }
    }

    std::vector<std::byte> EncodeMesh(const CompiledMesh& mesh)
    {
        Writer writer;
        writer.Value(MESH_FILE_MAGIC);
        writer.Value(MODEL_ASSET_VERSION);
        if (const auto* skinned = std::get_if<SkinnedMeshData>(&mesh))
        {
            writer.Value(uint8{1});
            WriteGeometry(writer, skinned->first);
            WriteSkeleton(writer, skinned->second);
        }
        else
        {
            const auto& geometry = std::get<MeshGeometry>(mesh);
            writer.Value(uint8{0});
            WriteGeometry(writer, geometry);
            writer.Value(geometry.bounds);
            writer.Value(static_cast<uint8>(geometry.hasBounds));
        }
        return std::move(writer.bytes);
    }

    std::vector<std::byte> EncodeAnim(const AnimSource& source)
    {
        Writer writer;
        writer.Value(ANIM_FILE_MAGIC);
        writer.Value(MODEL_ASSET_VERSION);
        WriteSkeleton(writer, source.skeleton);
        writer.Value(static_cast<uint32>(source.animations.size()));
        for (const Anim::AnimClip& clip : source.animations)
        {
            const std::vector<float> times = BakeTimes(clip);
            if (times.empty() || times.size() > MAX_ANIM_SAMPLES)
            {
                return {};
            }
            writer.Array(std::span<const char>{clip.name});
            writer.Value(clip.duration);
            writer.Array(std::span{times});
            writer.Value(static_cast<uint32>(clip.tracks.size()));
            for (const Anim::BoneTrack& track : clip.tracks)
            {
                WriteTrack(writer, track, times);
            }
        }
        return std::move(writer.bytes);
    }
}

#if defined(NS_GLB_CONVERTER_APP)
namespace
{
    using NS::OS::FileSystem;

    bool IsGlb(std::string_view path)
    {
        std::string extension = FileSystem::Extension(path);
        std::ranges::transform(extension, extension.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return extension == ".glb";
    }

    template <typename Geometry>
    bool OptimizeMesh(Geometry& geometry, bool optimizeTriangleOrder)
    {
        const std::size_t vertexCount = geometry.vertices.size();
        constexpr NS::uint32 unusedVertex = std::numeric_limits<NS::uint32>::max();
        if (geometry.indices.empty() || geometry.indices.size() % 3 != 0 || vertexCount > unusedVertex ||
            std::ranges::any_of(geometry.indices, [vertexCount](NS::uint32 index) { return index >= vertexCount; }))
        {
            return false;
        }

        // 透過マテリアルでは三角形の描画順が合成結果に影響する。
        // 並べ替えは素材の範囲ごとに行い、三角形を別の素材の範囲へ移さない。
        if (optimizeTriangleOrder)
        {
            std::vector<NS::SubMesh> ranges = geometry.subMeshes;
            if (ranges.empty())
            {
                ranges.push_back({0u, static_cast<NS::uint32>(geometry.indices.size()), 0u});
            }
            for (const NS::SubMesh& range : ranges)
            {
                NS::uint32* first = geometry.indices.data() + range.indexStart;
                meshopt_optimizeVertexCache(first, first, range.indexCount, vertexCount);
            }
        }

        std::vector<NS::uint32> remap(vertexCount);
        std::size_t nextVertex = meshopt_optimizeVertexFetchRemap(remap.data(), geometry.indices.data(),
                                                                 geometry.indices.size(), vertexCount);
        decltype(geometry.vertices) reordered(vertexCount);
        for (std::size_t i = 0; i < vertexCount; ++i)
        {
            // 参照されていない頂点も、元のデータを末尾に残す。
            const std::size_t destination = remap[i] == unusedVertex ? nextVertex++ : remap[i];
            reordered[destination] = geometry.vertices[i];
        }
        for (NS::uint32& index : geometry.indices)
        {
            index = remap[index];
        }
        geometry.vertices = std::move(reordered);
        return true;
    }

    // 前の変換で書いた "<頭>.<番号>.png|jpg" のうち、今回は書かなかった物を消す。番号の部分が数字でない物は触らない
    // 頭が .glb で終わらない時 (出力を引数で別の名前にした時) は、同じ名前の形の手で置いた画像と見分けられないので消さない
    bool RemoveStaleImages(const std::string& directory,
                           const std::string& prefix,
                           const std::vector<NS::GltfImage>& images)
    {
        if (!prefix.ends_with(".glb"))
        {
            return true;
        }
        for (const std::string& path : FileSystem::ListFiles(directory))
        {
            const std::string name = FileSystem::FileName(path);
            if (name.size() <= prefix.size() + 1 || name.compare(0, prefix.size(), prefix) != 0 ||
                name[prefix.size()] != '.')
            {
                continue;
            }
            const std::string_view rest = std::string_view{name}.substr(prefix.size() + 1);
            const std::size_t dot = rest.find('.');
            if (dot == 0 || dot == std::string_view::npos ||
                !std::ranges::all_of(rest.substr(0, dot), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }))
            {
                continue;
            }
            const std::string_view extension = rest.substr(dot + 1);
            if (extension != "png" && extension != "jpg")
            {
                continue;
            }
            const bool produced = std::ranges::any_of(images, [&name](const NS::GltfImage& image) { return image.fileName == name; });
            if (!produced && !FileSystem::RemoveFile(path))
            {
                return false;
            }
        }
        return true;
    }

    bool Convert(std::string_view input, std::string_view output, bool optimizeTriangleOrder)
    {
        const auto bytes = FileSystem::ReadAllBytes(input);
        if (!bytes)
        {
            return false;
        }
        constexpr std::string_view glbMagic = "glTF";
        if (bytes->size() < glbMagic.size() || std::memcmp(bytes->data(), glbMagic.data(), glbMagic.size()) != 0)
        {
            std::fprintf(stderr, "Input does not contain a GLB header: %.*s\n", static_cast<int>(input.size()), input.data());
            return false;
        }
        if (!FileSystem::CreateDirectories(FileSystem::ParentDirectory(output)))
        {
            return false;
        }
        const std::string directory = FileSystem::ParentDirectory(input);
        const std::string outputDirectory = FileSystem::ParentDirectory(output);
        const std::string imagePrefix = FileSystem::FileName(output);
        const NS::GltfFileDesc file{
            *bytes, input, directory, [](std::string_view path) { return FileSystem::ReadAllBytes(path); },
            imagePrefix,
        };
        const auto contents = NS::InspectGltf(file);
        if (!contents)
        {
            return false;
        }
        const std::string meshPath = std::string{output} + std::string{NS::COMPILED_MESH_SUFFIX};
        const std::string animPath = std::string{output} + std::string{NS::COMPILED_ANIM_SUFFIX};
        std::vector<std::byte> mesh;
        std::vector<std::byte> anim;
        std::vector<NS::GltfImage> images;
        if (contents->hasMesh)
        {
            NS::CompiledMesh geometry = contents->hasSkin ?
                NS::CompiledMesh{NS::ParseGltfSkinnedMesh(file)} : NS::CompiledMesh{NS::ParseGltfMesh(file)};
            auto* skinned = std::get_if<NS::SkinnedMeshData>(&geometry);
            // 画像は形の素材が指す物だけを書き出す。読めない画像は素材からも外れる
            images = NS::ParseGltfImages(file, skinned ? skinned->first.materials :
                                                         std::get<NS::MeshGeometry>(geometry).materials);
            const bool optimized = skinned ? OptimizeMesh(skinned->first, optimizeTriangleOrder) :
                                             OptimizeMesh(std::get<NS::MeshGeometry>(geometry), optimizeTriangleOrder);
            if (!optimized)
            {
                return false;
            }
            mesh = NS::EncodeMesh(geometry);
            if (!NS::LoadMeshData(mesh))
            {
                return false;
            }
        }
        if (contents->hasAnimation)
        {
            const NS::AnimSource animation = NS::ParseGltfAnimationSource(file);
            anim = NS::EncodeAnim(animation);
            if (!NS::LoadAnimData(anim))
            {
                return false;
            }
        }
        // 元データから種類が消えた場合は、以前の出力だけを取り除く。
        const auto write = [](const std::string& path, const std::vector<std::byte>& data) {
            if (data.empty())
            {
                return !FileSystem::Exists(path) || FileSystem::RemoveFile(path);
            }
            return FileSystem::ReplaceAllBytes(path, data);
        };
        for (const NS::GltfImage& image : images)
        {
            if (!FileSystem::ReplaceAllBytes(FileSystem::Combine(outputDirectory, image.fileName), image.bytes))
            {
                return false;
            }
        }
        return RemoveStaleImages(outputDirectory, imagePrefix, images) && write(meshPath, mesh) &&
               write(animPath, anim);
    }
}

int wmain(int argc, wchar_t** argv)
{
    const bool optimizeTriangleOrder = argc > 1 && std::wstring_view{argv[1]} == L"--optimize-triangle-order";
    const int firstPath = optimizeTriangleOrder ? 2 : 1;
    const int pathCount = argc - firstPath;
    if (pathCount < 1 || pathCount > 2)
    {
        std::fputs("Usage: GlbConverter [--optimize-triangle-order] <GLB file> [output file base]\n"
                   "  --optimize-triangle-order   Reorder opaque mesh triangles for vertex reuse.\n", stderr);
        return 2;
    }
    const std::string input = FileSystem::Normalize(NS::OS::StringUtils::Utf8FromWide(argv[firstPath]));
    const std::string output = pathCount == 2 ?
        FileSystem::Normalize(NS::OS::StringUtils::Utf8FromWide(argv[firstPath + 1])) : input;
    if (!IsGlb(input) || FileSystem::IsDirectory(input))
    {
        std::fprintf(stderr, "Input must be a .glb file: %s\n", input.c_str());
        return 1;
    }
    if (Convert(input, output, optimizeTriangleOrder))
    {
        return 0;
    }
    std::fprintf(stderr, "Conversion failed: %s\n", input.c_str());
    return 1;
}
#endif
