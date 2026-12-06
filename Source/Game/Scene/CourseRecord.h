#pragma once

//! コースを始めてからゴールまでの経過時間 (固定フレームの秒) とミスの回数
struct CourseRecord
{
    float seconds = 0.0f;
    int misses = 0;
};
