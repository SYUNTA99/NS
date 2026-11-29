#pragma once

#include <functional>
#include <utility>
#include <vector>

namespace NS
{
    //! 部品が持ち主へ送る引数の無い通知。登録した関数を、登録した順に呼ぶ
    //! 登録した関数が覚えた物 (持ち主の this など) は、通知を持つ部品より長く生きる事を登録する側が守る
    class Event
    {
    public:
        //! 空の関数は無視する
        void Subscribe(std::function<void()> callback)
        {
            if (!callback)
            {
                return;
            }
            m_callbacks.push_back(std::move(callback));
        }

        // TODO: 呼んでいる最中に Subscribe されると反復子が外れる。購読者が出た時に控えを取るか禁じるかを決める
        void Invoke() const noexcept
        {
            for (const std::function<void()>& callback : m_callbacks)
            {
                callback();
            }
        }

    private:
        std::vector<std::function<void()>> m_callbacks;
    };
} // namespace NS
