#include "../moduleslib.h"

#include "datamutex.h"

#include "Generic/execution/execution.h"

#include "taskqueue.h"

namespace Engine {
namespace Threading {

    DataMutex::Lock::Lock(DataMutex &mutex)
        : mMutex(mutex)
    {
        mutex.mMutex.lock_shared();
    }

    DataMutex::Lock::~Lock()
    {
        mMutex.run(mMutex.unlockRead(), false);
    }

    DataMutex::DataMutex(std::string_view name, TaskQueue &taskQueue)
        : mName(name)
        , mTaskQueue(taskQueue)
    {
    }

    DataMutex::~DataMutex()
    {
        assert(mReadQueue.empty());
        assert(mWriteQueue.empty());
    }

    const std::string &DataMutex::name() const
    {
        return mName;
    }

    DataMutex::Lock DataMutex::lockRead()
    {
        return { *this };
    }

    bool DataMutex::isWriteLockedByThisThread() const
    {
        return mWriteLockThread == std::this_thread::get_id();
    }

    bool DataMutex::lockImpl(LockState *state)
    {
        switch (state->mMode) {
        case AccessMode::READ:
            return lockRead(state);
        case AccessMode::WRITE:
            return lockWrite(state);
        default:
            throw 0;
        }
    }

    bool DataMutex::lockRead(LockState *state)
    {

        bool success = mMutex.try_lock_shared();
        if (!success) {
            mReadQueue.push(state);
            run(nullptr, false);
        }

        return success;
    }

    bool DataMutex::lockWrite(LockState *state)
    {
        mWriteQueue.push(state);
        run(nullptr, false);

        return false;
    }

    DataMutex::LockState *DataMutex::unlockImpl(LockState *state)
    {
        switch (state->mMode) {
        case AccessMode::READ:
            return unlockRead();
        case AccessMode::WRITE:
            return unlockWrite();
        default:
            throw 0;
        }
    }

    DataMutex::LockState *DataMutex::unlockRead()
    {
        LockState *head = mReadQueue.pop();
        if (!head)
            mMutex.unlock_shared();

        return head;
    }

    DataMutex::LockState *DataMutex::unlockWrite()
    {
        LockState *head = mWriteQueue.pop();
        if (!head) {
            mWriteLockThread = std::thread::id {};
            mMutex.unlock();
        }

        return head;
    }

    void DataMutex::run(LockState *state, bool mayWrite)
    {
        std::atomic<LockState *> initial = nullptr;
        std::atomic<LockState *> *nextPtr = &initial;
        while (true) {
            if (!state) {
                if (!mReadQueue.empty()) {
                    if (mMutex.try_lock_shared()) {
                        state = unlockRead();
                    }
                }
            }
            if (!state) {
                if (!mWriteQueue.empty()) {
                    if (!mayWrite) {
                        queue();
                    } else if (mMutex.try_lock()) {
                        mWriteLockThread = std::this_thread::get_id();
                        state = unlockWrite();
                    }
                }
            }

            if (!state)
                break;

            state->onLockAcquired();

            *nextPtr = state;
            nextPtr = &state->mNext;

            state = unlockImpl(state);
        }
        *nextPtr = nullptr;

        state = initial;
        while (state) {
            LockState *next = state->mNext;
            state->complete();
            state = next;
        }
    }

    bool DataMutex::cancel(LockState *state)
    {
        switch (state->mMode) {
        case AccessMode::READ:
            return mReadQueue.extract(state);
            break;
        case AccessMode::WRITE:
            return mWriteQueue.extract(state);
            break;
        default:
            throw 0;
        }
    }

    void DataMutex::queue()
    {
        mTaskQueue.queue([this]() {
            run(nullptr, true);
        });
    }

}
}
