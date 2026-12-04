#include "GlbConverter.h"

#if defined(NS_GLB_CONVERTER_APP)
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/StringUtils.h"

#include <cctype>
#include <cstdio>
#endif
#include "NSlib/Core/Types.h"

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Animation/AnimClip.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <array>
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

        bool OpenGltf(const GltfFileDesc& file, std::string_view caller, CgltfGuard& outFile)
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
                NS_LOG_ERROR(
                    Graphics, "{}: glTF parse 失敗 (path={}, code={})", caller, path, static_cast<int>(result));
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
                NS_LOG_ERROR(
                    Graphics, "{}: buffer 読込失敗 (path={}, code={})", caller, path, static_cast<int>(result));
                return false;
            }

            // accessor の読み出しは添字の範囲を見ないので、数の食い違いと親子の循環をここで断る
            result = cgltf_validate(outFile.data);
            if (result != cgltf_result_success)
            {
                NS_LOG_ERROR(Graphics,
                             "{}: glTF の中身が壊れている (path={}, code={})",
                             caller,
                             path,
                             static_cast<int>(result));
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

            for (std::size_t t = indexStart; t + 2 < outIndices.size(); t += 3)
            {
                std::swap(outIndices[t + 1], outIndices[t + 2]);
            }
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
                NS_LOG_WARN(
                    Graphics, "LoadGltfMesh: NORMAL 属性が無いため面法線から smooth normal を生成 (path={})", path);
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
        bool AcceptsPrimitive(const cgltf_primitive& prim, std::string_view caller, const std::string& path)
        {
            if (prim.type != cgltf_primitive_type_triangles)
            {
                NS_LOG_ERROR(Graphics,
                             "{}: 三角形以外の primitive を skip (path={}, type={})",
                             caller,
                             path,
                             static_cast<int>(prim.type));
                return false;
            }
            if (prim.has_draco_mesh_compression)
            {
                NS_LOG_ERROR(Graphics, "{}: Draco 圧縮 primitive は未対応のため skip (path={})", caller, path);
                return false;
            }
            return true;
        }

        void AppendMesh(const cgltf_mesh& mesh, const Float4x4& world, const std::string& path, MeshGeometry& geom)
        {
            for (cgltf_size p = 0; p < mesh.primitives_count; ++p)
            {
                const cgltf_primitive& prim = mesh.primitives[p];
                if (!AcceptsPrimitive(prim, "LoadGltfMesh", path))
                {
                    continue;
                }
                AppendPrimitive(prim, world, path, geom);
            }
        }
    }

    MeshGeometry ParseGltfMesh(const GltfFileDesc& file)
    {
        const std::string path{file.name};
        MeshGeometry geom;

        CgltfGuard guard;
        if (!OpenGltf(file, "LoadGltfMesh", guard))
        {
            return geom;
        }

        const cgltf_data& model = *guard.data;
        if (RequiresDraco(model))
        {
            NS_LOG_ERROR(Graphics, "LoadGltfMesh: KHR_draco_mesh_compression は未対応 (path={})", path);
            return geom;
        }

        bool anyNodeMesh = false;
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
            AppendMesh(*node.mesh, ReadColumnMajorMatrix(world), path, geom);
        }

        if (!anyNodeMesh)
        {
            constexpr Float4x4 identity = Matrix::Identity.ToFloat4x4();
            for (cgltf_size m = 0; m < model.meshes_count; ++m)
            {
                AppendMesh(model.meshes[m], identity, path, geom);
            }
        }

        if (geom.vertices.empty())
        {
            NS_LOG_ERROR(Graphics, "LoadGltfMesh: 有効な三角形ジオメトリが無い (path={})", path);
        }

        return geom;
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

        // 関節が 0・k_MaxBones 超え・inverse bind が無いか関節と数が違う skin は、ログを出して false
        bool BuildSkeletonBones(const cgltf_skin& skin, const std::string& path, std::vector<Anim::Bone>& outBones)
        {
            if (skin.joints_count == 0)
            {
                NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: skin の joint が 0 (path={})", path);
                return false;
            }
            if (skin.joints_count > k_MaxBones)
            {
                NS_LOG_ERROR(Graphics,
                             "LoadGltfSkinnedMesh: ボーン数 {} が上限 {} を超過 (path={})",
                             skin.joints_count,
                             k_MaxBones,
                             path);
                return false;
            }
            if (skin.inverse_bind_matrices == nullptr)
            {
                NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: inverse bind 行列が欠落 (path={})", path);
                return false;
            }
            if (skin.inverse_bind_matrices->count != skin.joints_count)
            {
                NS_LOG_ERROR(Graphics,
                             "LoadGltfSkinnedMesh: inverse bind 数 {} が joint 数 {} と不一致 (path={})",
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

        bool AppendSkinnedPrimitive(const cgltf_primitive& prim,
                                    cgltf_size jointsCount,
                                    const std::string& path,
                                    std::vector<SkinnedVertex>& vertices,
                                    std::vector<uint32>& indices)
        {
            const cgltf_accessor* posAcc = FindAttribute(prim, cgltf_attribute_type_position, 0);
            if (posAcc == nullptr)
            {
                NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: POSITION が無い (path={})", path);
                return false;
            }
            const cgltf_accessor* uvAcc = FindAttribute(prim, cgltf_attribute_type_texcoord, 0);
            const cgltf_accessor* normalAcc = FindAttribute(prim, cgltf_attribute_type_normal, 0);
            const cgltf_accessor* jointsAcc = FindAttribute(prim, cgltf_attribute_type_joints, 0);
            const cgltf_accessor* weightsAcc = FindAttribute(prim, cgltf_attribute_type_weights, 0);
            if (jointsAcc == nullptr || weightsAcc == nullptr)
            {
                NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: JOINTS_0 / WEIGHTS_0 が無い (path={})", path);
                return false;
            }

            const uint32 baseVertex = static_cast<uint32>(vertices.size());
            const cgltf_size vertexCount = posAcc->count;

            std::vector<Float3> computedNormals;
            if (normalAcc == nullptr)
            {
                NS_LOG_WARN(Graphics,
                            "LoadGltfSkinnedMesh: NORMAL が無いため面法線から smooth normal を生成 (path={})",
                            path);
                computedNormals = ComputeSmoothNormals(prim, *posAcc, vertexCount);
            }

            vertices.reserve(vertices.size() + vertexCount);
            for (cgltf_size i = 0; i < vertexCount; ++i)
            {
                SkinnedVertex v{};
                v.position = MirrorZ(ReadFloat3(*posAcc, i));
                v.uv = ReadVertexUv(uvAcc, i);

                Vector3 normal{MirrorZ(ReadVertexNormalRightHanded(normalAcc, computedNormals, i))};
                normal.Normalize();
                v.normal = normal.ToFloat3();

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
                        NS_LOG_ERROR(Graphics,
                                     "LoadGltfSkinnedMesh: joint index {} が joint 数 {} の範囲外 (path={})",
                                     joints[k],
                                     jointsCount,
                                     path);
                        return false;
                    }
                }
                v.weights = {weights[0], weights[1], weights[2], weights[3]};
                NormalizeJointWeights(joints, v.weights);
                std::copy(joints.begin(), joints.end(), v.joints);

                vertices.push_back(v);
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
                        NS_LOG_WARN(
                            Graphics, "glTF animation: target node/sampler が無いため skip (path={})", path);
                        continue;
                    }
                    if (channel.target_path == cgltf_animation_path_type_weights)
                    {
                        NS_LOG_WARN(Graphics, "glTF animation: target path が weights のため skip (path={})", path);
                        continue;
                    }
                    const int boneIndex = resolveBone(channel.target_node);
                    if (boneIndex < 0 || static_cast<std::size_t>(boneIndex) >= bones.size())
                    {
                        NS_LOG_WARN(Graphics, "glTF animation: target が骨に対応しないため skip (path={})", path);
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
                        NS_LOG_WARN(Graphics, "glTF animation: 入出力のキー数が一致しない (path={})", path);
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
                        NS_LOG_WARN(Graphics, "glTF animation: キー時刻が無効 (path={})", path);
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
                NS_LOG_ERROR(Graphics, "LoadGltfAnimationSource: animation 対象 node が無い (path={})", path);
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
                NS_LOG_ERROR(Graphics, "LoadGltfAnimationSource: animation 対象 node が無い (path={})", path);
                return false;
            }
            if (outBones.size() > k_MaxBones)
            {
                NS_LOG_ERROR(Graphics,
                             "LoadGltfAnimationSource: ボーン数 {} が上限 {} を超過 (path={})",
                             outBones.size(),
                             k_MaxBones,
                             path);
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
        if (!OpenGltf(file, "LoadGltfSkinnedMesh", guard))
        {
            return data;
        }

        const cgltf_data& model = *guard.data;
        if (RequiresDraco(model))
        {
            NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: KHR_draco_mesh_compression は未対応 (path={})", path);
            return data;
        }

        const cgltf_node* skinnedNode = FindSkinnedMeshNode(model);
        if (skinnedNode == nullptr)
        {
            NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: skin 付き mesh node が無い (path={})", path);
            return data;
        }

        const cgltf_skin& skin = *skinnedNode->skin;

        std::vector<Anim::Bone> bones;
        if (!BuildSkeletonBones(skin, path, bones))
        {
            return data;
        }

        // 同一 skin を共有する全 mesh node を連結する
        std::vector<SkinnedVertex> vertices;
        std::vector<uint32> indices;
        for (cgltf_size n = 0; n < model.nodes_count; ++n)
        {
            const cgltf_node& node = model.nodes[n];
            if (node.mesh == nullptr || node.skin != &skin)
            {
                continue;
            }
            const cgltf_mesh& mesh = *node.mesh;
            for (cgltf_size p = 0; p < mesh.primitives_count; ++p)
            {
                const cgltf_primitive& prim = mesh.primitives[p];
                if (!AcceptsPrimitive(prim, "LoadGltfSkinnedMesh", path))
                {
                    continue;
                }
                if (!AppendSkinnedPrimitive(prim, skin.joints_count, path, vertices, indices))
                {
                    return data;
                }
            }
        }

        if (vertices.empty())
        {
            NS_LOG_ERROR(Graphics, "LoadGltfSkinnedMesh: 有効な skinned 三角形ジオメトリが無い (path={})", path);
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

        data.first.vertices = std::move(vertices);
        data.first.indices = std::move(indices);
        data.second = Anim::Skeleton(std::move(bones));
        data.second.SetRootTransform(ComputeSkeletonRootTransform(skin));
        return data;
    }

    AnimSource ParseGltfAnimationSource(const GltfFileDesc& file)
    {
        const std::string path{file.name};
        AnimSource source;

        CgltfGuard guard;
        if (!OpenGltf(file, "LoadGltfAnimationSource", guard))
        {
            return source;
        }

        const cgltf_data& model = *guard.data;
        if (model.animations_count == 0)
        {
            NS_LOG_ERROR(Graphics, "LoadGltfAnimationSource: animation が無い (path={})", path);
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
                clip.duration >= static_cast<float>(detail::k_MaxAnimSamples) / sampleRate)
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
                channels |= Anim::k_PositionChannel;
            }
            if (!track.rotationValues.empty())
            {
                channels |= Anim::k_RotationChannel;
            }
            if (!track.scaleValues.empty())
            {
                channels |= Anim::k_ScaleChannel;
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
        writer.Value(detail::k_MeshFileMagic);
        writer.Value(detail::k_ModelAssetVersion);
        if (const auto* skinned = std::get_if<SkinnedMeshData>(&mesh))
        {
            writer.Value(uint8{1});
            writer.Array(std::span{skinned->first.vertices});
            writer.Array(std::span{skinned->first.indices});
            WriteSkeleton(writer, skinned->second);
        }
        else
        {
            const auto& geometry = std::get<MeshGeometry>(mesh);
            writer.Value(uint8{0});
            writer.Array(std::span{geometry.vertices});
            writer.Array(std::span{geometry.indices});
            writer.Value(geometry.bounds);
            writer.Value(static_cast<uint8>(geometry.hasBounds));
        }
        return std::move(writer.bytes);
    }

    std::vector<std::byte> EncodeAnim(const AnimSource& source)
    {
        Writer writer;
        writer.Value(detail::k_AnimFileMagic);
        writer.Value(detail::k_ModelAssetVersion);
        WriteSkeleton(writer, source.skeleton);
        writer.Value(static_cast<uint32>(source.animations.size()));
        for (const Anim::AnimClip& clip : source.animations)
        {
            const std::vector<float> times = BakeTimes(clip);
            if (times.empty() || times.size() > detail::k_MaxAnimSamples)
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

    bool IsModel(std::string_view path)
    {
        std::string extension = FileSystem::Extension(path);
        std::ranges::transform(extension, extension.begin(),
                               [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return extension == ".glb" || extension == ".gltf";
    }

    bool Convert(std::string_view input, std::string_view output)
    {
        const auto bytes = FileSystem::ReadAllBytes(input);
        if (!bytes || !FileSystem::CreateDirectories(FileSystem::ParentDirectory(output)))
        {
            return false;
        }
        const std::string directory = FileSystem::ParentDirectory(input);
        const NS::GltfFileDesc file{
            *bytes, input, directory, [](std::string_view path) { return FileSystem::ReadAllBytes(path); },
        };
        const auto contents = NS::InspectGltf(file);
        if (!contents)
        {
            return false;
        }
        const std::string meshPath = std::string{output} + std::string{NS::k_CompiledMeshSuffix};
        const std::string animPath = std::string{output} + std::string{NS::k_CompiledAnimSuffix};
        std::vector<std::byte> mesh;
        std::vector<std::byte> anim;
        if (contents->hasMesh)
        {
            const NS::CompiledMesh geometry = contents->hasSkin ?
                NS::CompiledMesh{NS::ParseGltfSkinnedMesh(file)} : NS::CompiledMesh{NS::ParseGltfMesh(file)};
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
        return write(meshPath, mesh) && write(animPath, anim);
    }
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2 || argc > 3)
    {
        std::fputs("Usage: GlbConverter <glTF file> [output file base]\n", stderr);
        return 2;
    }
    const std::string input = FileSystem::Normalize(NS::OS::StringUtils::Utf8FromWide(argv[1]));
    const std::string output = argc == 3 ?
        FileSystem::Normalize(NS::OS::StringUtils::Utf8FromWide(argv[2])) : input;
    if (IsModel(input) && !FileSystem::IsDirectory(input) && Convert(input, output))
    {
        return 0;
    }
    std::fprintf(stderr, "Conversion failed: %s\n", input.c_str());
    return 1;
}
#endif
