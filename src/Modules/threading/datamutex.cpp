#include "../moduleslib.h"

#include "datamutex.h"

#include "Generic/execution/execution.h"

#include "taskqueue.h"

namespace Engine {
namespace Threading {

    DataMutex::Lock::Lock(DataMutex &mutex, AccessMode mode)
        : LockState { mutex, mode }
    {
        if (!mutex.lockImpl(this, mode == AccessMode::WRITE)) {
            std::unique_lock lock { mCvMutex };
            mCv.wait(lock, [this]() { return mWasTriggered; });
        }
    }

    DataMutex::Lock::~Lock()
    {
        mMutex.run(mMutex.unlockImpl(this), mMode == AccessMode::WRITE);
    }

    bool DataMutex::Lock::onLockAcquired(bool mayWrite)
    {
        if (mMode == AccessMode::READ) {
            [[maybe_unused]] bool success = mMutex.mMutex.try_lock_shared();
            assert(success);
        }

        {
            std::unique_lock lock { mCvMutex };
            mWasTriggered = true;
        }
        mCv.notify_one();

        return false;
    }

    void DataMutex::Lock::complete()
    {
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

    DataMutex::Lock DataMutex::lock(AccessMode mode)
    {
        return { *this, mode };
    }

    bool DataMutex::lockImpl(LockState *state, bool mayWrite)
    {
        switch (state->mMode) {
        case AccessMode::READ:
            return lockRead(state);
        case AccessMode::WRITE:
            return lockWrite(state, mayWrite);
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

    bool DataMutex::lockWrite(LockState *state, bool mayWrite)
    {
        bool success = mayWrite && mMutex.try_lock();
        if (!success) {
            mWriteQueue.push(state);
            run(nullptr, mayWrite);
        }

        return success;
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
        if (!head)
            mMutex.unlock();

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
                    if (mMutex.try_lock()) {
                        state = unlockWrite();
                    }
                }
            }

            if (!state)
                break;

            AccessMode mode = state->mMode;

            if (state->onLockAcquired(mayWrite)) {
                *nextPtr = state;
                nextPtr = &state->mNext;
            } else if (mode == AccessMode::WRITE) {
                break;
            }

            switch (mode) {
            case AccessMode::READ:
                state = unlockRead();
                break;
            case AccessMode::WRITE:
                state = unlockWrite();
                break;
            default:
                throw 0;
            }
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

    void DataMutex::queue(LockState *state)
    {
        mTaskQueue.queue([this, state]() {
            run(state, true);
        });
    }

}
}
