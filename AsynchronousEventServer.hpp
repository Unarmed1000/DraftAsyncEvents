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

#include "AsyncStateEventRegisterTaskMessage.hpp"
#include "AsyncStateEventUnregisterMessage.hpp"
#include "AsynchronousServiceMessageHandlerRegistry.hpp"
#include "DeferredWeakCallbackUtil.hpp"
#include "IBasicMessageSender.hpp"
#include "WeakEventCallbackHandle.hpp"

#include <concepts>
#include <cstddef>
#include <exception>
#include <memory>
#include <utility>
#include <vector>

namespace MB::Framework::Core::ServiceType::Async::State
{
  template <typename T>
    requires std::equality_comparable<T>
  class AsynchronousEventServer
  {
    struct ListenerRecord
    {
      std::shared_ptr<Queue::IBasicMessageSender> SourceQueue;
      std::weak_ptr<WeakCallback::WeakEventCallbackHandle> Handle;
    };

    T m_state;
    std::vector<ListenerRecord> m_listeners;

  public:
    AsynchronousEventServer(AsynchronousServiceMessageHandlerRegistry& registry, T initialState)
      : m_state(std::move(initialState))
    {
      registry.Register<Messages::AsyncStateEventRegisterTaskMessage>(
        [this](Messages::AsyncStateEventRegisterTaskMessage& message) { OnRegister(message); });
      registry.Register<Messages::AsyncStateEventUnregisterMessage>(
        [this](Messages::AsyncStateEventUnregisterMessage& message) { OnUnregister(message); });
    }

    [[nodiscard]] const T& Value() const noexcept { return m_state; }

    void SetValue(T value)
    {
      if (m_state == value)
        return;

      m_state = std::move(value);

      // Process the listeners backwards so we can remove all invalid ones directly
      for (std::size_t i = m_listeners.size(); i-- > 0;)
      {
        if (auto handle = m_listeners[i].Handle.lock())
        {
          PostStateChangedEvent(m_listeners[i].SourceQueue, handle);
        }
        else
        {
          m_listeners.erase(m_listeners.begin() + static_cast<std::ptrdiff_t>(i));
        }
      }
    }

  private:
    void OnRegister(Messages::AsyncStateEventRegisterTaskMessage& message)
    {
      auto taskCompletionSource = message.AcquireTaskCompletionSource();
      auto sourceQueue = taskCompletionSource.SourceQueue;
      auto callbackHandle = message.CallbackHandle;
      try
      {
        m_listeners.push_back(ListenerRecord{sourceQueue, std::weak_ptr<WeakCallback::WeakEventCallbackHandle>(callbackHandle)});
        taskCompletionSource.SetResult(true);
      }
      catch (const std::exception& ex)
      {
        taskCompletionSource.SetException(ex);
        callbackHandle.reset();
      }

      if (callbackHandle)
      {
        PostStateChangedEvent(sourceQueue, callbackHandle);
      }
    }

    void OnUnregister(Messages::AsyncStateEventUnregisterMessage& message)
    {
      const auto& callbackHandle = message.CallbackHandle;
      for (std::size_t i = m_listeners.size(); i-- > 0;)
      {
        if (auto handle = m_listeners[i].Handle.lock())
        {
          if (handle.get() == callbackHandle.get())
          {
            m_listeners.erase(m_listeners.begin() + static_cast<std::ptrdiff_t>(i));
            return;
          }
        }
        else
        {
          // Clean up dead listeners while we're here
          m_listeners.erase(m_listeners.begin() + static_cast<std::ptrdiff_t>(i));
        }
      }
    }

    void PostStateChangedEvent(const std::shared_ptr<Queue::IBasicMessageSender>& sourceQueue,
                               const std::shared_ptr<WeakCallback::WeakEventCallbackHandle>& callbackHandle)
    {
      if (!Queue::Deferred::TryDeferEventCallback(sourceQueue, callbackHandle, m_state))
      {
        Trace("Failed to send event");
      }
    }

    static void Trace(const char* /*message*/) noexcept
    {
      // TODO: wire to a real logger; NLog dropped during port.
    }
  };
}
