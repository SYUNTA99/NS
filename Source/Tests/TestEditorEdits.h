#pragma once

// エディタの編集を、本人の操作と同じ経路でテストから行う関数

#include "Editor/EditorController.h"
#include "NSlib/Core/Windows/Input.h"
#include "NSlib/Core/Windows/Keyboard.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <gtest/gtest.h>

inline void PressCtrlKey(NS::Ed::EditorController& editor, NS::OS::Keyboard& keyboard, NS::OS::Key key)
{
    keyboard.OnKeyDown(NS::OS::Key::Ctrl);
    keyboard.OnKeyDown(key);
    editor.Tick();
    NS::OS::Input::Get().Update();
    keyboard.OnKeyUp(key);
    keyboard.OnKeyUp(NS::OS::Key::Ctrl);
    editor.Tick();
}

//! インスペクタのサブオブジェクトの一覧の行と同じ経路で、actor の姿勢の項目 fieldName に value を書く
template <class Value>
void WritePoseField(NS::Ed::EditorController& editor,
                    NS::SceneActor* actor,
                    const char* fieldName,
                    const Value& value)
{
    NS_ASSERT(Game, actor != nullptr, "WritePoseField: 渡したアクターか部品が無い");
    const NS::SubObjInfo* row = nullptr;
    NS::ForEachReflectedSubObj(actor, [&](const NS::SubObjInfo& candidate, const NS::Object* part) {
        if (part == &actor->Transform())
        {
            row = &candidate;
        }
    });
    ASSERT_NE(row, nullptr);
    const NS::FieldDesc* field = NS::FindField(actor->Transform().GetReflection(), fieldName);
    ASSERT_NE(field, nullptr);
    ASSERT_EQ(field->set(&actor->Transform(), &value), NS::FieldWriteResult::Written);
    editor.NoteFieldEdit(actor, *row, fieldName);
}
