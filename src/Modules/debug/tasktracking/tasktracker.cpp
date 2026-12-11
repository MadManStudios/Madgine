#include "../../moduleslib.h"

#include "tasktracker.h"

#include "../../threading/taskpromise.h"
#include "../../threading/taskqueue.h"

namespace Engine {
namespace Debug {

    namespace Tasks {

        static std::mutex sMutex;

        static std::deque<std::source_location> sTasksInFlight;

        size_t TaskTracker::onAssign(std::source_location location)
        {
            std::lock_guard guard { sMutex };

            sTasksInFlight.emplace_back(std::move(location));
            return sTasksInFlight.size();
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
            //std::lock_guard guard { mMutex };
            //mEvents.emplace_back(Event::DESTROY, ident);
            //auto count = mTasksInFlight.erase(ident);
            //assert(count == 1);
        }

        const std::source_location &TaskTracker::getTraceback(size_t id)
        {
            std::lock_guard guard { sMutex };
            return sTasksInFlight.at(id - 1);
        }

        const std::deque<TaskTracker::Event> &TaskTracker::events() const
        {
            return mEvents;
        }

        std::deque<std::source_location> TaskTracker::tasksInFlight()
        {
            std::lock_guard guard { sMutex };
            return sTasksInFlight;
        }

        size_t onAssign(std::source_location location)
        {
            return TaskTracker::onAssign(std::move(location));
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

        void onDestroy(size_t id)
        {
            TaskTracker::onDestroy(id);
        }
    }

}
}
