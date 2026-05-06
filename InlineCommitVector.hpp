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

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace MB::Base::Container
{
  // A vector that tracks committed vs pending elements.
  // New elements are added as pending. Commit() advances them to committed.
  // Committed elements are in [0..CommittedCount), pending in [CommittedCount..Count).
  template <typename T>
  class InlineCommitVector
  {
    std::vector<T> m_vector;
    std::size_t m_committedCount = 0;

  public:
    InlineCommitVector() = default;

    // Source-fidelity ctor: the C# bool argument was a sentinel to disambiguate
    // from the capacity ctor; it carries no semantics. Kept for parity.
    explicit InlineCommitVector(bool /*dummy*/) noexcept {}

    explicit InlineCommitVector(std::size_t initialCapacity)
    {
      m_vector.reserve(initialCapacity);
    }

    [[nodiscard]] bool IsEmpty() const noexcept { return m_vector.empty(); }
    [[nodiscard]] std::size_t Count() const noexcept { return m_vector.size(); }
    [[nodiscard]] std::size_t CommittedCount() const noexcept { return m_committedCount; }
    [[nodiscard]] std::size_t PendingCount() const noexcept { return m_vector.size() - m_committedCount; }
    [[nodiscard]] bool HasPending() const noexcept { return m_vector.size() > m_committedCount; }
    [[nodiscard]] bool IsValid() const noexcept { return true; }

    [[nodiscard]] std::span<const T> CommittedSpan() const noexcept
    {
      return {m_vector.data(), m_committedCount};
    }

    [[nodiscard]] std::span<const T> PendingSpan() const noexcept
    {
      return {m_vector.data() + m_committedCount, m_vector.size() - m_committedCount};
    }

    [[nodiscard]] std::span<const T> AllSpan() const noexcept
    {
      return {m_vector.data(), m_vector.size()};
    }

    [[nodiscard]] T& operator[](std::size_t index) noexcept { return m_vector[index]; }
    [[nodiscard]] const T& operator[](std::size_t index) const noexcept { return m_vector[index]; }

    void Add(T element)
    {
      m_vector.push_back(std::move(element));
    }

    void Commit() noexcept
    {
      m_committedCount = m_vector.size();
    }

    bool Remove(const T& element)
    {
      auto it = std::find(m_vector.begin(), m_vector.end(), element);
      if (it == m_vector.end())
        return false;

      RemoveAt(static_cast<std::size_t>(it - m_vector.begin()));
      return true;
    }

    void RemoveAt(std::size_t index)
    {
      if (index < m_committedCount)
        --m_committedCount;
      m_vector.erase(m_vector.begin() + static_cast<std::ptrdiff_t>(index));
    }

    void Clear(bool /*zeroFreed*/ = true) noexcept
    {
      m_vector.clear();
      m_committedCount = 0;
    }
  };
}
