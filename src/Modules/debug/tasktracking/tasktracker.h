#pragma once

#include "Platform/debug/stacktrace.h"

namespace Engine {
namespace Debug {

    namespace Tasks {

        MODULES_EXPORT size_t onAssign(std::source_location location);
        MODULES_EXPORT void onDestroy(size_t id);

        MODULES_EXPORT void onResume(size_t id, uint16_t depth);
        MODULES_EXPORT uint16_t onSuspend(size_t id);

        MODULES_EXPORT void onEnter(size_t id);
        MODULES_EXPORT void onReturn(size_t id);

        struct MODULES_EXPORT TaskTracker {

            static size_t onAssign(std::source_location location);
            void onEnter(size_t id, std::chrono::high_resolution_clock::time_point timePoint = std::chrono::high_resolution_clock::now());
            void onReturn(size_t id, std::chrono::high_resolution_clock::time_point timePoint = std::chrono::high_resolution_clock::now());
            void onResume(size_t id, uint16_t depth, std::chrono::high_resolution_clock::time_point timePoint = std::chrono::high_resolution_clock::now());
            uint16_t onSuspend(size_t id, std::chrono::high_resolution_clock::time_point timePoint = std::chrono::high_resolution_clock::now());
            static void onDestroy(size_t id);

            static const std::source_location &getTraceback(size_t id);

            struct Event {
                enum Type : uint8_t {
                    ENTER,
                    RETURN,
                    RESUME,
                    SUSPEND
                } mType;
                uint16_t mDepth;
                size_t mIdentifier;
                std::chrono::high_resolution_clock::time_point mTimePoint = std::chrono::high_resolution_clock::now();

                Event(Type type, size_t ident = 0, std::chrono::high_resolution_clock::time_point timePoint = std::chrono::high_resolution_clock::now(), uint16_t depth = 0)
                    : mType(type)
                    , mIdentifier(ident)
                    , mTimePoint(timePoint)
                    , mDepth(depth)
                {
                }
            };

            const std::deque<Event> &events() const;
            static std::deque<std::source_location> tasksInFlight();

            std::mutex mMutex;

            std::thread::id mThread;
        private:
            std::deque<Event> mEvents;
            uint16_t mDepth = 0;
            std::stack<uint16_t> mDepthStack;
        };

    }

}
}
