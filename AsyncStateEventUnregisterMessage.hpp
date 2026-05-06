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

#include "WeakEventCallbackHandle.hpp"

#include <memory>
#include <utility>

namespace MB::Framework::Core::ServiceType::Async::Messages
{
  // Stub. Real impl is a Message subclass identifying which listener to drop.
  class AsyncStateEventUnregisterMessage
  {
  public:
    std::shared_ptr<WeakCallback::WeakEventCallbackHandle> CallbackHandle;

    AsyncStateEventUnregisterMessage() = default;

    explicit AsyncStateEventUnregisterMessage(std::shared_ptr<WeakCallback::WeakEventCallbackHandle> callbackHandle) noexcept
      : CallbackHandle(std::move(callbackHandle))
    {
    }
  };
}
