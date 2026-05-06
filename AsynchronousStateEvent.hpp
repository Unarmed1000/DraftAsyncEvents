//****************************************************************************************************************************************************
//* Zero-Clause BSD (0BSD)
//*
//* Copyright (c) 2026, Mana Battery
//*
//* Permission to use, copy, modify, and/or distribute this software for any purpose with or without fee is hereby granted.
//*
//* THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
//* MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
//* WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
//* OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
//****************************************************************************************************************************************************

#pragma once

#include "AsyncTaskBasicMessage.hpp"
#include "AsyncStateEventRegisterTaskMessage.hpp"
#include "AsyncStateEventUnregisterMessage.hpp"
#include "CustomTaskCompletionSource.hpp"
#include "FireAndForgetBasicMessage.hpp"
#include "IBasicMessageSender.hpp"
#include "IWeakCallbackCreator.hpp"
#include "IWeakCallbackReceiver.hpp"
#include "InlineCommitVector.hpp"
#include "ServiceProviderId.hpp"
#include "WeakEventCallbackHandle.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

namespace MB::Framework::Core::ServiceType::Async::State
{
  // A self-contained helper for lazy proxy-side state event subscriptions.
  // Caches the latest state value, deduplicates (skips if same value), and
  // delivers cached state to new subscribers via Process().
  template <typename T>
    requires std::equality_comparable<T>
  class AsynchronousStateEvent
  {
  public:
    using HandlerType = std::function<void(const T&)>;

  private:
    struct HandlerRecord
    {
      HandlerType Handler;
      std::uint64_t Token;
      bool IsRemoved;
    };

    struct RegistryImpl
    {
      Base::Container::InlineCommitVector<HandlerRecord> Handlers{true};
      int RemovedCount = 0;
      std::uint64_t NextToken = 1;
      bool IsDispatching = false;
      bool IsDisposed = false;
      std::function<void()> OnActiveCountReachedZero;

      [[nodiscard]] int ActiveCount() const noexcept
      {
        return static_cast<int>(Handlers.Count()) - RemovedCount;
      }

      std::uint64_t Add(HandlerType handler)
      {
        const auto token = NextToken++;
        Handlers.Add(HandlerRecord{std::move(handler), token, false});
        return token;
      }

      void Unsubscribe(std::uint64_t token) noexcept
      {
        if (IsDisposed)
          return;

        if (IsDispatching)
        {
          MarkRemoved(token);
        }
        else
        {
          DirectRemove(token);
          if (ActiveCount() == 0 && OnActiveCountReachedZero)
            OnActiveCountReachedZero();
        }
      }

      void MarkRemoved(std::uint64_t token) noexcept
      {
        for (std::size_t i = 0; i < Handlers.Count(); ++i)
        {
          auto& record = Handlers[i];
          if (!record.IsRemoved && record.Token == token)
          {
            record.IsRemoved = true;
            ++RemovedCount;
            return;
          }
        }
      }

      void DirectRemove(std::uint64_t token) noexcept
      {
        for (std::size_t i = 0; i < Handlers.Count(); ++i)
        {
          if (Handlers[i].Token == token)
          {
            if (Handlers[i].IsRemoved)
              --RemovedCount;
            Handlers.RemoveAt(i);
            return;
          }
        }
      }

      void Sweep() noexcept
      {
        for (std::size_t i = Handlers.Count(); i-- > 0;)
        {
          if (Handlers[i].IsRemoved)
            Handlers.RemoveAt(i);
        }
        RemovedCount = 0;
      }
    };

  public:
    class Subscription
    {
      std::weak_ptr<RegistryImpl> m_registry;
      std::uint64_t m_token = 0;

      friend class AsynchronousStateEvent<T>;
      Subscription(std::weak_ptr<RegistryImpl> registry, std::uint64_t token) noexcept
        : m_registry(std::move(registry)), m_token(token)
      {
      }

    public:
      Subscription() = default;
      Subscription(const Subscription&) = delete;
      Subscription& operator=(const Subscription&) = delete;

      Subscription(Subscription&& other) noexcept
        : m_registry(std::move(other.m_registry)), m_token(other.m_token)
      {
        other.m_token = 0;
        other.m_registry.reset();
      }

      Subscription& operator=(Subscription&& other) noexcept
      {
        if (this != &other)
        {
          reset();
          m_registry = std::move(other.m_registry);
          m_token = other.m_token;
          other.m_token = 0;
          other.m_registry.reset();
        }
        return *this;
      }

      ~Subscription() { reset(); }

      void reset() noexcept
      {
        if (m_token != 0)
        {
          if (auto registry = m_registry.lock())
            registry->Unsubscribe(m_token);
          m_token = 0;
          m_registry.reset();
        }
      }

      [[nodiscard]] std::uint64_t release() noexcept
      {
        const auto token = m_token;
        m_token = 0;
        m_registry.reset();
        return token;
      }

      [[nodiscard]] explicit operator bool() const noexcept
      {
        return m_token != 0 && !m_registry.expired();
      }
    };

  private:
    std::shared_ptr<RegistryImpl> m_registry;
    std::shared_ptr<Queue::IBasicMessageSender> m_responseQueue;
    std::shared_ptr<Queue::IBasicMessageSender> m_serviceQueue;
    Consumer::ServiceProviderId m_serviceProviderId;
    std::shared_ptr<WeakCallback::IWeakCallbackCreator> m_callbackCreator;
    std::shared_ptr<WeakCallback::IWeakCallbackReceiver> m_callbackReceiver;
    std::shared_ptr<WeakCallback::WeakEventCallbackHandle> m_callbackHandle;
    std::shared_ptr<Queue::Task<bool>> m_registrationTask;
    T m_cachedState{};
    bool m_hasReceivedState = false;
    bool m_isRegistered = false;
    bool m_isDisposed = false;

  public:
    AsynchronousStateEvent(
      std::shared_ptr<Queue::IBasicMessageSender> responseQueue,
      std::shared_ptr<Queue::IBasicMessageSender> serviceQueue,
      Consumer::ServiceProviderId serviceProviderId,
      std::shared_ptr<WeakCallback::IWeakCallbackCreator> callbackCreator)
      : m_registry(std::make_shared<RegistryImpl>()),
        m_responseQueue(std::move(responseQueue)),
        m_serviceQueue(std::move(serviceQueue)),
        m_serviceProviderId(serviceProviderId),
        m_callbackCreator(std::move(callbackCreator))
    {
      m_registry->OnActiveCountReachedZero = [this]() {
        if (m_isRegistered)
          Unregister();
      };
    }

    ~AsynchronousStateEvent() { Dispose(); }

    AsynchronousStateEvent(const AsynchronousStateEvent&) = delete;
    AsynchronousStateEvent& operator=(const AsynchronousStateEvent&) = delete;
    AsynchronousStateEvent(AsynchronousStateEvent&&) = delete;
    AsynchronousStateEvent& operator=(AsynchronousStateEvent&&) = delete;

    [[nodiscard]] Subscription Subscribe(HandlerType handler)
    {
      if (m_isDisposed)
        throw std::logic_error("AsynchronousStateEvent is disposed");
      if (!handler)
        throw std::invalid_argument("handler is null");

      const auto token = m_registry->Add(std::move(handler));

      if (!m_isRegistered)
        Register();

      return Subscription{m_registry, token};
    }

    void Process()
    {
      if (m_isDisposed)
        return;

      if (m_registrationTask && m_registrationTask->IsCompleted)
        m_registrationTask.reset();

      if (m_registry->Handlers.HasPending() && m_hasReceivedState)
      {
        const auto pendingStart = m_registry->Handlers.CommittedCount();
        const auto pendingEnd = m_registry->Handlers.Count();
        m_registry->Handlers.Commit();
        Dispatch(m_cachedState, pendingStart, pendingEnd);
      }
    }

    void Dispose()
    {
      if (m_isDisposed)
        return;

      m_isDisposed = true;
      m_registry->IsDisposed = true;

      if (m_isRegistered)
        Unregister();

      m_registry->Handlers.Clear();
      m_registry->RemovedCount = 0;
    }

    [[nodiscard]] std::size_t HandlerCount() const noexcept { return m_registry->Handlers.Count(); }
    [[nodiscard]] std::size_t CommittedCount() const noexcept { return m_registry->Handlers.CommittedCount(); }
    [[nodiscard]] std::size_t PendingCount() const noexcept { return m_registry->Handlers.PendingCount(); }
    [[nodiscard]] int RemovedCount() const noexcept { return m_registry->RemovedCount; }
    [[nodiscard]] bool IsRegistered() const noexcept { return m_isRegistered; }
    [[nodiscard]] bool HasReceivedState() const noexcept { return m_hasReceivedState; }

  private:
    void OnStateReceived(const T& value)
    {
      if (m_isDisposed)
        return;

      if (m_hasReceivedState && m_cachedState == value)
        return;

      m_cachedState = value;
      m_hasReceivedState = true;

      m_registry->Handlers.Commit();
      Dispatch(m_cachedState, 0, m_registry->Handlers.CommittedCount());
    }

    void Dispatch(const T& value, std::size_t startIndex, std::size_t endIndex)
    {
      m_registry->IsDispatching = true;
      try
      {
        for (std::size_t i = startIndex; i < endIndex; ++i)
        {
          auto& record = m_registry->Handlers[i];
          if (!record.IsRemoved)
            record.Handler(value);
        }
      }
      catch (...)
      {
        FinishDispatch();
        throw;
      }
      FinishDispatch();
    }

    void FinishDispatch()
    {
      m_registry->IsDispatching = false;
      if (m_registry->RemovedCount > 0)
        m_registry->Sweep();
      if (m_registry->ActiveCount() == 0 && m_isRegistered)
        Unregister();
    }

    void Register()
    {
      m_callbackReceiver = m_callbackCreator->CreateReceiver();
      m_callbackHandle = m_callbackReceiver->template CreateEventCallback<T>(
        [this](const T& value) { OnStateReceived(value); });

      Queue::CustomTaskCompletionSource<bool> taskCompletionSource(m_responseQueue);
      Messages::AsyncStateEventRegisterTaskMessage message(m_callbackHandle, taskCompletionSource);

      const Queue::Basic::AsyncTaskBasicMessage<Messages::AsyncStateEventRegisterTaskMessage>
        wrapped(m_responseQueue, m_serviceProviderId, message);

      if (!m_serviceQueue->TryPush(wrapped))
      {
        m_callbackReceiver->RemoveEventCallback(m_callbackHandle);
        m_callbackCreator->DestroyReceiver(m_callbackReceiver);
        m_callbackReceiver.reset();
        m_callbackHandle.reset();
        // Equivalent to NLog g_logger.Warn("Failed to send register message").
        return;
      }

      m_registrationTask = taskCompletionSource.GetTask();
      m_isRegistered = true;
    }

    void Unregister()
    {
      if (m_callbackHandle)
      {
        const Messages::AsyncStateEventUnregisterMessage unregisterMessage(m_callbackHandle);
        const Queue::Basic::FireAndForgetBasicMessage<Messages::AsyncStateEventUnregisterMessage>
          wrapped(m_serviceProviderId, unregisterMessage);
        m_serviceQueue->TryPush(wrapped);
      }

      if (m_callbackReceiver)
      {
        if (m_callbackHandle)
          m_callbackReceiver->RemoveEventCallback(m_callbackHandle);
        m_callbackCreator->DestroyReceiver(m_callbackReceiver);
      }

      m_callbackReceiver.reset();
      m_callbackHandle.reset();
      m_registrationTask.reset();
      m_cachedState = T{};
      m_hasReceivedState = false;
      m_isRegistered = false;
    }
  };
}
