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

#include <functional>
#include <memory>

namespace MB::Framework::Core::WeakCallback
{
  // Stub. Real interface manages weak callback registrations, dispatching
  // events through the receiver. The dummy hands out fresh handles and
  // discards everything.
  class IWeakCallbackReceiver
  {
  public:
    virtual ~IWeakCallbackReceiver() = default;

    // Mirrors the C# extension method CreateEventCallback<T>(Action<T>).
    // Real impl stores the handler keyed off the produced handle.
    template <typename U>
    [[nodiscard]] std::shared_ptr<WeakEventCallbackHandle> CreateEventCallback(
      std::function<void(const U&)> /*handler*/)
    {
      return std::make_shared<WeakEventCallbackHandle>();
    }

    virtual bool RemoveEventCallback(const std::shared_ptr<WeakEventCallbackHandle>& /*handle*/) { return true; }
  };
}
