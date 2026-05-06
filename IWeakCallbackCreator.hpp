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

#include "IWeakCallbackReceiver.hpp"

#include <memory>

namespace MB::Framework::Core::WeakCallback
{
  // Stub. Real interface owns receiver lifetimes; pairs CreateReceiver()
  // with DestroyReceiver().
  class IWeakCallbackCreator
  {
  public:
    virtual ~IWeakCallbackCreator() = default;

    [[nodiscard]] virtual std::shared_ptr<IWeakCallbackReceiver> CreateReceiver() = 0;
    virtual bool DestroyReceiver(std::shared_ptr<IWeakCallbackReceiver> /*receiver*/) = 0;
  };
}
