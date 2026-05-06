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

#include "BasicMessage.hpp"
#include "ServiceProviderId.hpp"

namespace MB::Framework::Core::Queue::Basic
{
  // Stub. Real impl is a readonly struct carrying TargetId and Content.
  // Templated on the content type to keep the stub allocation-free.
  template <typename TContent>
  struct FireAndForgetBasicMessage : BasicMessage
  {
    FireAndForgetBasicMessage(Consumer::ServiceProviderId /*targetId*/,
                              const TContent& /*content*/) noexcept
    {
    }
  };
}
