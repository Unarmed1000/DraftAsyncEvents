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
#include "IBasicMessageSender.hpp"
#include "ServiceProviderId.hpp"

#include <memory>

namespace MB::Framework::Core::Queue::Basic
{
  // Stub. Real impl is a readonly struct carrying SourceQueue, TargetId,
  // Content, and an optional message pool. Used to push async-task messages.
  // Templated on the content type so any opaque message can flow through
  // without forcing a virtual hierarchy here.
  template <typename TContent>
  struct AsyncTaskBasicMessage : BasicMessage
  {
    AsyncTaskBasicMessage(std::shared_ptr<IBasicMessageSender> /*sourceQueue*/,
                          Consumer::ServiceProviderId /*targetId*/,
                          const TContent& /*content*/) noexcept
    {
    }
  };
}
