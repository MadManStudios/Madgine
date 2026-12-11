#include "../../moduleslib.h"

#include "tasktracker.h"

#include "../../threading/taskpromise.h"
#include "../../threading/taskqueue.h"

namespace Engine {
namespace Debug {

    namespace Tasks {

        static std::mutex sMutex;

        static std::deque<const char *> sTaskNames;

        size_t TaskTracker::onAssign(const char *name)
        {
            std::lock_guard guard { sMutex };

            sTaskNames.emplace_back(name);
            size_t id = sTaskNames.size();
            mTasksInFlight.insert(id);
            return id;
        }

        void TaskTracker::onEnter(size_t id, std::chrono::high_resolution_clock::time_point timePoint)
        {
            std::lock_guard guard { mMutex };
            mEvents.emplace_back(Event::ENTER, id, timePoint, mDepth++);
        }

        void TaskTracker::onReturn(size_t id, std::chrono::high_resolution_clock::time_point timePoint)
        {
            std::lock_guard guard { mMutex };
            mEvents.emplace_back(Event::RETURN, id, timePoint, --mDepth);
        }

        void TaskTracker::onResume(size_t id, uint16_t depth, std::chrono::high_resolution_clock::time_point timePoint)
        {
            std::lock_guard guard { mMutex };
            mDepthStack.push(mDepth);
            mDepth += depth;
            mEvents.emplace_back(Event::RESUME, id, timePoint, mDepth++);            
        }

        uint16_t TaskTracker::onSuspend(size_t id, std::chrono::high_resolution_clock::time_point timePoint)
        {
            std::lock_guard guard { mMutex };            
            mEvents.emplace_back(Event::SUSPEND, id, timePoint, --mDepth);
            uint16_t depth = mDepth - mDepthStack.top();
            mDepth = mDepthStack.top();
            mDepthStack.pop();
            return depth;            
        }

        void TaskTracker::onDestroy(size_t id)
        {
            std::lock_guard guard { mMutex };
            //mEvents.emplace_back(Event::DESTROY, ident);
            auto count = mTasksInFlight.erase(id);
            assert(count == 1);
        }

        const char *TaskTracker::getTaskName(size_t id)
        {
            std::lock_guard guard { sMutex };
            return sTaskNames.at(id - 1);
        }

        const std::deque<TaskTracker::Event> &TaskTracker::events() const
        {
            return mEvents;
        }

        std::set<size_t> TaskTracker::tasksInFlight()
        {
            std::lock_guard guard { mMutex };
            return mTasksInFlight;
        }

        size_t onAssign(Threading::TaskQueue *queue, const char *name)
        {
            return queue->mTracker.onAssign(name);
        }

        void onEnter(size_t id)
        {
            Threading::TaskQueue::currentThreadQueue()->mTracker.onEnter(id);
        }

        void onReturn(size_t id)
        {
            Threading::TaskQueue::currentThreadQueue()->mTracker.onReturn(id);
        }

        void onResume(size_t id, uint16_t depth)
        {
            Threading::TaskQueue::currentThreadQueue()->mTracker.onResume(id, depth);            
        }

        uint16_t onSuspend(size_t id)
        {
            return Threading::TaskQueue::currentThreadQueue()->mTracker.onSuspend(id);
        }

        void onDestroy(Threading::TaskQueue *queue, size_t id)
        {
            queue->mTracker.onDestroy(id);
        }
    }

}
}
