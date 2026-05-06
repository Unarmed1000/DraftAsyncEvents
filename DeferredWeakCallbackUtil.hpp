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

#include "IBasicMessageSender.hpp"
#include "WeakEventCallbackHandle.hpp"

#include <memory>

namespace MB::Framework::Core::Queue::Deferred
{
  // Stub. Real impl wraps the value in a deferred message and pushes it
  // onto the source queue. The dummy returns false so callers exercise the
  // "failed to send" trace path during smoke tests.
  template <typename T>
  inline bool TryDeferEventCallback(
    const std::shared_ptr<IBasicMessageSender>& /*sourceQueue*/,
    const std::shared_ptr<WeakCallback::WeakEventCallbackHandle>& /*callbackHandle*/,
    const T& /*value*/) noexcept
  {
    return false;
  }
}
