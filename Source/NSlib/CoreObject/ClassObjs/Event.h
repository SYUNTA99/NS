#pragma once

#include <functional>
#include <utility>
#include <vector>

namespace NS
{
    //! 部品が持ち主へ送る通知。登録した関数を、登録した順に Args を渡して呼ぶ
    //! 登録した関数が覚えた物 (持ち主の this など) は、通知を持つ部品より長く生きる事を登録する側が守る
    template <class... Args>
    class Event
    {
    public:
        //! 空の関数は無視する
        void Subscribe(std::function<void(Args...)> callback)
        {
            if (!callback)
            {
                return;
            }
            m_callbacks.push_back(std::move(callback));
        }

        // TODO: 呼んでいる最中に Subscribe されると反復子が外れる。購読者が出た時に控えを取るか禁じるかを決める
        void Invoke(Args... args) const noexcept
        {
            for (const std::function<void(Args...)>& callback : m_callbacks)
            {
                callback(args...);
            }
        }

    private:
        std::vector<std::function<void(Args...)>> m_callbacks;
    };
} // namespace NS
