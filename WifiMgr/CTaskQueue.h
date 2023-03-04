#pragma once

#include <functional>
#include <queue>
#include <thread>

class CTaskQueue
{
public:
    typedef std::function<void(void* param)> function_;

    struct TaskElement
    {
        function_ func = nullptr;
        void* param = nullptr;

        TaskElement() {}
        TaskElement(const function_& f, void* p)
            : func(f), param(p) {}
    };

public:
    CTaskQueue() :m_bStop(false) {}
    ~CTaskQueue() {}

    void push(const TaskElement& funcElem)
    {
        m_queueTask.push(funcElem);
    }

    void run()
    {
        while (!m_bStop)
        {
            while (!m_queueTask.empty())
            {
                auto funcStruct = m_queueTask.front();
                m_queueTask.pop();
                if (funcStruct.func)
                {
                    funcStruct.func(funcStruct.param);
                }
            }

            std::this_thread::sleep_for(std::chrono::microseconds(1));
        }
    }

    void stop()
    {
        m_bStop = true;
    }

private:
    bool m_bStop;
    std::queue<TaskElement> m_queueTask;
};



