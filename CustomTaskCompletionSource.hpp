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

#include <exception>
#include <memory>

namespace MB::Framework::Core::Queue
{
  // Stub. Real impl wraps System.Threading.Tasks.TaskCompletionSource<T>.
  // The dummy holds a shared Task<T> state so SetResult/SetException can be
  // observed through the Task accessor.
  template <typename T>
  struct Task
  {
    bool IsCompleted = false;
    T Result{};
  };

  // Stub. Real impl wakes the source queue on every result method.
  template <typename T>
  class CustomTaskCompletionSource
  {
    std::shared_ptr<Task<T>> m_task = std::make_shared<Task<T>>();

  public:
    std::shared_ptr<IBasicMessageSender> SourceQueue;

    CustomTaskCompletionSource() = default;

    explicit CustomTaskCompletionSource(std::shared_ptr<IBasicMessageSender> sourceQueue) noexcept
      : SourceQueue(std::move(sourceQueue))
    {
    }

    [[nodiscard]] std::shared_ptr<Task<T>> GetTask() const noexcept { return m_task; }
    [[nodiscard]] bool IsValid() const noexcept { return static_cast<bool>(m_task); }
    [[nodiscard]] bool IsDefault() const noexcept { return !m_task; }

    void SetResult(T value) noexcept
    {
      if (m_task)
      {
        m_task->Result = std::move(value);
        m_task->IsCompleted = true;
      }
    }

    void SetException(const std::exception& /*ex*/) noexcept
    {
      if (m_task)
        m_task->IsCompleted = true;
    }

    void SetCanceled() noexcept
    {
      if (m_task)
        m_task->IsCompleted = true;
    }
  };
}
