# cpp/server — async state event port

> **⚠ Rough, simplified, AI-generated initial port.** This is a first-pass machine translation of the Mana Battery C# `MB.Framework` async state-event classes into C++20. It is **not production code** — the port has been **simplified** relative to the original, and **logging was removed**. Treat it as a starting point for review and iteration, not a drop-in replacement.

A **very simplified** C++20 port of MB.Framework's async state-event machinery from the C# codebase — reduced to the bare publish/subscribe shape, with most of the real-world plumbing stubbed or stripped. The classes implement a **publish/subscribe** model where a service-side **publisher** (`AsynchronousEventServer<T>`) holds a single piece of state and pushes change notifications to client-side **subscriber helpers** (`AsynchronousStateEvent<T>` / `AsynchronousEvent<T>`) over a message queue.

The port is **header-only**, includes a `CMakeLists.txt` for CMake 4+, and ships with a `main.cpp` driver that forces every template through the compiler.

---

## Big picture

```mermaid
flowchart LR
  subgraph SERVICE [Service thread]
    Server[AsynchronousEventServer of T]
    State[m_state]
    Listeners["m_listeners (weak_ptrs)"]
    Server --- State
    Server --- Listeners
  end

  subgraph QUEUE [Message queue layer]
    SrvQ[(service queue)]
    RspQ[(response queue)]
  end

  subgraph CLIENT [Client threads]
    Ev[AsynchronousStateEvent of T]
    Reg["RegistryImpl (shared)"]
    Sub1[Subscription]
    Sub2[Subscription]
    Ev -- shared_ptr --> Reg
    Sub1 -. weak_ptr .-> Reg
    Sub2 -. weak_ptr .-> Reg
  end

  Ev -- Register / Unregister --> SrvQ --> Server
  Server -- DeferredWeakCallbackUtil --> RspQ --> Ev
```

- The **server** owns the canonical `T`. When `SetValue(new)` differs from the cached value, every alive listener gets notified (dead `weak_ptr` records are pruned).
- The **client** events lazily register with the server the moment the first handler subscribes, and lazily unregister when the last one drops. Between those events they cache (`AsynchronousStateEvent`) or forward (`AsynchronousEvent`) what the server sends.

---

## Event vs StateEvent — pick one

Both client helpers wrap the same register / unregister / dispatch machinery. The difference is **what happens to the value in flight**.

| | `AsynchronousEvent<T>` | `AsynchronousStateEvent<T>` |
|---|---|---|
| **Mental model** | A **stream** of pulses. Every emission delivers, even if the payload repeats. | A **value held**. The latest value is cached and re-delivered to late subscribers. |
| **Use when** | The signal is a notification — "user clicked", "frame ended", "gift received". You want every emit. | The signal is a piece of state — "login status", "current score", "match phase". You want the latest, and joiners should sync up without waiting. |
| Caches latest value | no | yes |
| Skips identical re-deliveries | no | yes (uses `operator==`) |
| Replays cache to late subscribers | no | yes, via `Process()` |
| `T` constraints | none | `std::equality_comparable<T>` |
| Backing handler container | `std::vector<HandlerRecord>` | `InlineCommitVector<HandlerRecord>` |
| What `Process()` does | poll registration task | poll task **and** replay cached value to pending subscribers |

Roughly: `AsynchronousStateEvent` is a `BehaviorSubject` (replays last value); `AsynchronousEvent` is a plain `Subject` (no replay, no dedup).

Both expose the same subscribe API — `[[nodiscard]] Subscription Subscribe(handler)` — so the only thing the call site has to decide is which class to construct.

---

## Class relationships (client side)

```mermaid
classDiagram
  class AsynchronousStateEvent~T~ {
    +Subscribe(handler) Subscription
    +Process()
    +Dispose()
    -SharedRegistry m_registry
    -T m_cachedState
    -bool m_isRegistered
  }

  class RegistryImpl {
    +InlineCommitVector Handlers
    +bool IsDispatching
    +bool IsDisposed
    +int RemovedCount
    +Callback OnActiveCountReachedZero
    +Add(handler) uint64
    +Unsubscribe(token)
  }

  class Subscription {
    -WeakRegistry m_registry
    -uint64 m_token
    +reset()
    +release() uint64
    +bool()
  }

  AsynchronousStateEvent --> RegistryImpl : owns shared_ptr
  Subscription ..> RegistryImpl : weak_ptr
```

Why this shape:
- The `RegistryImpl` is the only thing a `Subscription` needs to talk to. Keeping it in a `shared_ptr` means a `Subscription` can outlive the event without UB — the `weak_ptr` simply expires and the unsubscribe becomes a no-op.
- The event itself stays non-movable. Its `RegistryImpl::OnActiveCountReachedZero` callback captures `this` of the event; moving the event would dangle that capture. Non-movable + unique_ptr-shaped `Subscription` covers every relocation use case the caller actually needs.

---

## First subscriber: lazy register

```mermaid
sequenceDiagram
  participant Caller
  participant Event as AsynchronousStateEvent
  participant Reg as RegistryImpl
  participant Receiver as IWeakCallbackReceiver
  participant SrvQ as service queue

  Caller->>Event: Subscribe(handler)
  Event->>Reg: Add(handler) -> token
  Note over Reg: handler appended as PENDING
  Event->>Event: !m_isRegistered ? Register()
  Event->>Receiver: CreateEventCallback for T (OnStateReceived)
  Receiver-->>Event: WeakEventCallbackHandle
  Event->>SrvQ: TryPush(AsyncTaskBasicMessage{RegisterTaskMessage})
  Event-->>Caller: Subscription{registry, token}
  Note over Caller: holds RAII handle
```

Subscribe returns a move-only `Subscription`. Dropping it is the **only** way to unsubscribe — there is no `OnChanged -=` analogue.

---

## State arrives → dispatch

```mermaid
sequenceDiagram
  participant Server as AsynchronousEventServer
  participant SrvQ as service queue
  participant Receiver as IWeakCallbackReceiver
  participant Event as AsynchronousStateEvent
  participant Reg as RegistryImpl
  participant H1 as handler 1
  participant H2 as handler 2

  Server->>Server: SetValue(v) — value differs
  Server->>SrvQ: DeferredWeakCallbackUtil::TryDeferEventCallback(handle, v)
  SrvQ->>Receiver: invoke wrapped callback
  Receiver->>Event: OnStateReceived(v)
  Event->>Event: cachedState = v, hasReceivedState = true
  Event->>Reg: Handlers.Commit(), pending becomes committed
  Event->>Reg: IsDispatching = true
  Reg->>H1: Handler(v)
  Reg->>H2: Handler(v)
  Event->>Reg: IsDispatching = false, Sweep() if needed
```

The `Commit()` step is the cache-replay mechanism: any handlers that subscribed *before* this event arrives — but after `Register()` was sent — get the very first state delivery for free.

---

## Late subscriber: replay via Process

```mermaid
sequenceDiagram
  participant Caller
  participant Event as AsynchronousStateEvent
  participant Reg as RegistryImpl
  participant H_late as late handler

  Note over Event: hasReceivedState = true, prior state cached
  Caller->>Event: Subscribe(late handler)
  Event->>Reg: Add(handler), appended as PENDING
  Note over Reg: committed = N, pending count = 1

  Caller->>Event: Process()
  Event->>Event: HasPending and hasReceivedState
  Event->>Reg: Commit()
  Event->>Reg: Dispatch over new pending range
  Reg->>H_late: Handler(cachedState)
```

`Process()` is the user's pulse — typically called once per frame / per main-loop tick. It is also where the registration `Task<bool>` is observed for completion.

---

## Same-value dedup

```mermaid
sequenceDiagram
  participant Server as AsynchronousEventServer
  participant Event as AsynchronousStateEvent
  participant Reg as RegistryImpl
  participant H1 as handler

  Server->>Event: OnStateReceived(42)
  Event->>Event: cachedState = 42
  Event->>Reg: Dispatch(42)
  Reg->>H1: Handler(42)

  Server->>Event: OnStateReceived(42) -- same value
  Event->>Event: hasReceivedState && cachedState == value -> RETURN
  Note over Event: handler is NOT invoked
```

This dedup is `AsynchronousStateEvent`-only — `AsynchronousEvent` would happily forward the second `42` to every subscriber. See the [Event vs StateEvent](#event-vs-stateevent--pick-one) table for the full comparison.

---

## Mark + sweep: handler unsubscribes mid-dispatch

If a handler unsubscribes itself (or a sibling) while another handler is being invoked, we **cannot** mutate the handler vector — we'd invalidate the iterator the dispatch loop is using. Instead, we mark the entry as removed and sweep after the loop ends.

```mermaid
sequenceDiagram
  participant Reg as RegistryImpl
  participant H1 as handler 1
  participant Sub2 as Subscription 2

  Note over Reg: IsDispatching = true
  Reg->>H1: Handler(v)
  H1->>Sub2: drop (RAII)
  Sub2->>Reg: Unsubscribe(token2)
  Reg->>Reg: IsDispatching ? MarkRemoved(token2)
  Note over Reg: handler 2 record.IsRemoved = true, RemovedCount increments
  Note over Reg: dispatch loop continues, skips IsRemoved
  Reg->>Reg: FinishDispatch -> Sweep removes flagged entries
  Reg->>Reg: ActiveCount == 0 ? OnActiveCountReachedZero()
```

When a `Subscription` drops *outside* dispatch, the registry can erase the entry directly:

```mermaid
sequenceDiagram
  participant Sub as Subscription
  participant Reg as RegistryImpl
  participant Event as AsynchronousStateEvent

  Sub->>Reg: Unsubscribe(token)
  Note over Reg: IsDispatching = false
  Reg->>Reg: DirectRemove(token) - erase in place
  Reg->>Reg: ActiveCount == 0 ?
  Reg->>Event: OnActiveCountReachedZero()
  Event->>Event: m_isRegistered ? Unregister()
```

---

## Lazy unregister: last subscriber drops

```mermaid
sequenceDiagram
  participant Caller
  participant Sub as Subscription
  participant Reg as RegistryImpl
  participant Event as AsynchronousStateEvent
  participant Receiver as IWeakCallbackReceiver
  participant SrvQ as service queue

  Caller->>Sub: dtor (out of scope)
  Sub->>Reg: Unsubscribe(token)
  Reg->>Reg: DirectRemove
  Reg->>Reg: ActiveCount == 0
  Reg->>Event: OnActiveCountReachedZero()
  Event->>SrvQ: TryPush(FireAndForgetBasicMessage{UnregisterMessage})
  Event->>Receiver: RemoveEventCallback(handle)
  Event->>Event: m_isRegistered = false, cachedState reset
```

Symmetric with the lazy-register flow on the way in. The next `Subscribe` will spin everything back up.

---

## Server side: SetValue → fan-out

```mermaid
sequenceDiagram
  participant App as Service code
  participant Server as AsynchronousEventServer
  participant L1 as listener 1 (alive)
  participant L2 as listener 2 (dead weak_ptr)
  participant Defer as DeferredWeakCallbackUtil

  App->>Server: SetValue(new)
  Server->>Server: m_state == new ? RETURN
  Server->>Server: m_state = new
  Note over Server: iterate listeners in REVERSE
  Server->>L1: handle.lock()
  L1-->>Server: shared_ptr (alive)
  Server->>Defer: TryDeferEventCallback(srcQueue, handle, m_state)
  Server->>L2: handle.lock()
  L2-->>Server: nullptr (expired)
  Server->>Server: erase listener 2 in place
```

The reverse iteration is what makes "remove dead listeners while iterating" safe — index `i-1` is unaffected by `erase(begin + i)`.

---

## Lifetime safety: event dies before subscription

This is what `weak_ptr<RegistryImpl>` buys us.

```mermaid
sequenceDiagram
  participant Owner
  participant Event as AsynchronousStateEvent
  participant Reg as RegistryImpl
  participant Sub as Subscription

  Note over Event,Reg: Event holds shared_ptr to Reg
  Owner->>Event: Subscribe(...)
  Event-->>Owner: returns Subscription with weak_ptr + token

  Owner->>Event: dtor
  Event->>Event: Dispose() sets IsDisposed = true
  Note over Reg: last shared_ptr drops, Reg destructs
  Note over Sub: weak_ptr is now expired

  Owner->>Sub: dtor
  Sub->>Sub: m_registry.lock() returns nullptr
  Note over Sub: silent no-op, no UB
```

If the `Subscription` outlives the `Event`, dropping it does nothing. If the `Subscription` is dropped while the `Event` is still alive, the unsubscribe routes through the registry exactly as designed.

---

## InlineCommitVector — committed vs pending

`InlineCommitVector<T>` is the data structure powering `AsynchronousStateEvent`'s replay-to-late-subscribers behavior. It's just a `std::vector<T>` plus an integer marking the boundary between "old" entries and "new" entries.

```mermaid
flowchart LR
  subgraph V [Vector layout]
    direction LR
    a[idx 0]
    b[idx 1]
    c[idx 2]
    d[idx 3]
    e[idx 4]
  end
  CC[CommittedCount = 3] -.-> c
  Cm[committed range] --- a & b & c
  Pn[pending range] --- d & e
```

- `Add(x)` pushes onto the back — always pending.
- `Commit()` slides the boundary to `Count()` — every pending entry becomes committed in one step.
- `RemoveAt(i)` decrements `CommittedCount` if `i < CommittedCount`, keeping the partition consistent.
- `operator[]` is full-range access; the partition is metadata, not a wall.

The state event uses this so that `OnStateReceived` only dispatches to the entries that existed before the dispatch began (committed range), and `Process()` later sweeps the remaining pending entries with the cached value.

---

## Files

| File | Role |
|---|---|
| `AsynchronousEventServer.hpp` | Server-side publisher (round 1 port) |
| `AsynchronousEvent.hpp` | Client subscriber, no caching |
| `AsynchronousStateEvent.hpp` | Client subscriber, caching + dedup + replay |
| `InlineCommitVector.hpp` | Real port of `MB.Base.Container.InlineCommitVector<T>` |
| `IBasicMessageSender.hpp` | Stub — message queue interface |
| `BasicMessage.hpp` / `AsyncTaskBasicMessage.hpp` / `FireAndForgetBasicMessage.hpp` | Stubs — message envelopes |
| `IWeakCallbackCreator.hpp` / `IWeakCallbackReceiver.hpp` / `WeakEventCallbackHandle.hpp` | Stubs — weak callback subsystem |
| `CustomTaskCompletionSource.hpp` | Stub — `Task<T>`-style completion source |
| `ServiceProviderId.hpp` | Stub — opaque service identifier |
| `DeferredWeakCallbackUtil.hpp` | Stub — `TryDeferEventCallback` indirection on the server |
| `AsyncStateEventRegisterTaskMessage.hpp` / `AsyncStateEventUnregisterMessage.hpp` | Stubs — register/unregister wire messages |
| `AsynchronousServiceMessageHandlerRegistry.hpp` | Stub — server-side message handler registration |
| `CMakeLists.txt` / `main.cpp` | Build + smoke test driver |

The "Stub" files are minimal placeholders — they exist to make every header compile end-to-end. Real implementations would replace them piece by piece without disturbing the ported logic.

---

## Build

```
cmake -S cpp/server -B cpp/server/build
cmake --build cpp/server/build --config Release
./cpp/server/build/Release/server.exe
```

The driver (`main.cpp`) instantiates `AsynchronousEventServer<int>`, `AsynchronousEvent<int>`, `AsynchronousStateEvent<int>`, and `InlineCommitVector<int>`, then exercises subscribe → drop → process flows. A successful exit-0 means every member template parses and links.
