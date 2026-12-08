#pragma once

// Game 側のプリコンパイルヘッダ。Editor のライブラリは Game を読まないので Editor/EditorPch.h を使う

#include "NSlib/App/App.h"
#include "NSlib/Core/Core.h"
#include "NSlib/Core/Math.h"
#include "NSlib/D3D11/D3D11.h"
#include "NSlib/CoreRender/CoreRender.h"
#include "NSlib/Phys/Phys.h"
#include "NSlib/Core/Windows/Windows.h"

// Object 層は一括ヘッダを持たないため、層の公開ヘッダを直接並べる
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/CapsuleCollider.h"
#include "NSlib/CoreObject/SubObjs/Collider.h"
#include "NSlib/CoreObject/SubObjs/MeshCollider.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "Game/Player/PlayerInput.h"
#include "NSlib/CoreObject/SubObjs/Shadow.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/ActorRef.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/CoreObject/Scene/SceneManager.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreRender/RenderContext.h"

#include "NSlib/CommonStl.h"

#include <algorithm>
#include <cmath>
