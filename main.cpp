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

#include "AsynchronousEvent.hpp"
#include "AsynchronousEventServer.hpp"
#include "AsynchronousStateEvent.hpp"
#include "InlineCommitVector.hpp"

#include <memory>

namespace
{
  // Trivial IWeakCallbackCreator that returns fresh receivers and accepts destroys.
  // Lets the client-side templates be instantiated and exercised end-to-end.
  class StubCallbackCreator final : public MB::Framework::Core::WeakCallback::IWeakCallbackCreator
  {
  public:
    std::shared_ptr<MB::Framework::Core::WeakCallback::IWeakCallbackReceiver> CreateReceiver() override
    {
      return std::make_shared<MB::Framework::Core::WeakCallback::IWeakCallbackReceiver>();
    }

    bool DestroyReceiver(std::shared_ptr<MB::Framework::Core::WeakCallback::IWeakCallbackReceiver>) override
    {
      return true;
    }
  };

  class StubMessageSender final : public MB::Framework::Core::Queue::IBasicMessageSender
  {
  };
}

int main()
{
  using namespace MB::Framework::Core::ServiceType::Async;

  // Round 1: server side.
  AsynchronousServiceMessageHandlerRegistry registry;
  State::AsynchronousEventServer<int> server(registry, 0);
  server.SetValue(42);

  // InlineCommitVector smoke test.
  MB::Base::Container::InlineCommitVector<int> commitVec(true);
  commitVec.Add(1);
  commitVec.Add(2);
  commitVec.Commit();
  commitVec.Add(3);
  (void)commitVec[0];
  commitVec.RemoveAt(1);

  // Client side wiring.
  auto responseQueue = std::make_shared<StubMessageSender>();
  auto serviceQueue = std::make_shared<StubMessageSender>();
  auto creator = std::make_shared<StubCallbackCreator>();
  MB::Framework::Consumer::ServiceProviderId providerId;

  // AsynchronousEvent<int> exercise: subscribe -> drop -> process -> dispose.
  {
    State::AsynchronousEvent<int> ev(responseQueue, serviceQueue, providerId, creator);
    {
      auto sub = ev.Subscribe([](const int&) {});
      (void)static_cast<bool>(sub);
    }  // sub dtor unsubscribes; active count reaches 0 -> Unregister.
    ev.Process();
  }

  // AsynchronousStateEvent<int> exercise: same flow plus Process replaying cache.
  {
    State::AsynchronousStateEvent<int> stateEv(responseQueue, serviceQueue, providerId, creator);
    auto sub = stateEv.Subscribe([](const int&) {});
    stateEv.Process();
    sub.reset();
  }

  return 0;
}
