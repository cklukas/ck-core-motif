# UI-thread completion marshalling (`<Xm/Completion.h>`)

`<Xm/Completion.h>` (WP-14) provides an opt-in, additive ABI 9 API in `libXm`
for marshalling independently owned background-worker results back to the
owning Xt UI thread through `XtAppAddInput`.

> **UI-thread marshalling only — not thread-safe widgets.**
> This API does **not** make Xt, Xlib, or Motif widgets safe for concurrent
> access. All widget creation, resource mutation, callback dispatch, and display
> calls remain strictly confined to the owning Xt UI thread. Applications that
> do not spawn worker threads incur no hidden threads, no global queue, and no
> new threading dependency.

## Core objects and thread-affinity rules

| Handle | UI-thread-only operations | Thread-safe operations (any thread) |
| --- | --- | --- |
| `XmCompletionChannel` | `XmCompletionChannelCreate`, `XmCompletionChannelDrain`, `XmCompletionChannelShutdown` | `XmCompletionChannelRef`, `XmCompletionChannelUnref`, `XmCompletionChannelPost`, `XmCompletionChannelIsClosed`, `XmCompletionChannelGetPendingCount` |
| `XmCompletionToken` | — | `XmCompletionTokenCreate`, `XmCompletionTokenRef`, `XmCompletionTokenUnref`, `XmCompletionTokenCancel`, `XmCompletionTokenIsCancelled` |
| `XmCompletionTarget` | `XmCompletionTargetCreate`, `XmCompletionTargetInvalidate`, `XmCompletionTargetGetWidget` | `XmCompletionTargetRef`, `XmCompletionTargetUnref`, `XmCompletionTargetIsAlive` |

Internally, each `XmCompletionChannel` maintains a per-channel mutex-protected
FIFO queue and a coalesced 1-byte non-blocking POSIX wakeup pipe (`FD_CLOEXEC`
and `O_NONBLOCK`) registered on the owning `XtAppContext` with `XtAppAddInput`.
No worker path calls Xt, Xlib, or reads widget memory, and no two internal
mutexes are ever held simultaneously.

## Result ownership contract

Ownership transfer is atomic with the return status of
`XmCompletionChannelPost()`:

```c
XmCompletionStatus XmCompletionChannelPost(
    XmCompletionChannel channel,
    XmCompletionToken token,          /* optional */
    XmCompletionTarget target,        /* optional */
    void *result,                     /* caller-owned payload */
    XmCompletionDestroyProc destroy_result,
    XmCompletionDeliverProc deliver_proc,
    XtPointer client_data);
```

- **When `XmCompletionChannelPost()` returns `XmCOMPLETION_OK`:** ownership of
  `result` transfers to `channel`. Exactly one of the following runs on the
  owning Xt UI thread (with no internal mutexes held):
  1. If the channel is open, `token` is not cancelled, `target` (when provided)
     is still live, and `deliver_proc` is non-`NULL`, `deliver_proc(channel,
     target_widget, result, client_data)` executes on the UI thread and takes
     ownership of `result`.
  2. Otherwise (cancellation, widget retirement, channel shutdown, or a `NULL`
     `deliver_proc`), `destroy_result(result)` executes on the UI thread (if
     non-`NULL`) and `deliver_proc` is skipped.
- **When `XmCompletionChannelPost()` returns any other status**
  (`XmCOMPLETION_CLOSED`, `XmCOMPLETION_CANCELLED`,
  `XmCOMPLETION_TARGET_DESTROYED`, `XmCOMPLETION_INVALID_ARGUMENT`,
  `XmCOMPLETION_NO_MEMORY`, or `XmCOMPLETION_IO_ERROR`): ownership of `result`
  remains with the caller. `libXm` never invokes `destroy_result` from a worker
  thread.

## Cancellation and widget retirement

- **Cancellation (`XmCompletionToken`):** Call `XmCompletionTokenCancel(token)`
  from any thread. Workers can poll `XmCompletionTokenIsCancelled(token)` at
  work boundaries without locking, and any already-queued items carrying `token`
  are discarded on the UI thread via `destroy_result` instead of invoking
  `deliver_proc`.
- **Widget retirement (`XmCompletionTarget`):** Call
  `XmCompletionTargetCreate(widget)` on the owning UI thread to attach an
  `XmNdestroyCallback` guard. Pass a retained `XmCompletionTargetRef(target)`
  to worker threads instead of raw `Widget` pointers. If the widget is
  destroyed (including during Xt Phase-1 destruction before Phase-2 callbacks
  run) or explicitly retired with `XmCompletionTargetInvalidate(target)`:
  - `XmCompletionTargetIsAlive(target)` becomes `False` immediately (safe to
    poll from worker threads without touching Xt).
  - Subsequent `XmCompletionChannelPost()` calls fail with
    `XmCOMPLETION_TARGET_DESTROYED`.
  - Any queued completions targeting that widget are discarded on the UI thread
    via `destroy_result`, eliminating widget pointer-reuse (ABA) and
    use-after-free hazards.

## Reentrancy and event-loop fairness

Each Xt input wakeup and each `XmCompletionChannelDrain()` call snapshots the
sequence high-water mark at entry and pops items one by one while releasing the
channel mutex before invoking callbacks:

- Callbacks may safely post follow-up completions, cancel other tokens, destroy
  target or sibling widgets, call `XmCompletionChannelDrain()` reentrantly, or
  call `XmCompletionChannelShutdown()` and `XmCompletionChannelUnref()` on the
  active channel.
- Items posted after the snapshot remain queued with the wakeup pipe re-armed so
  continuous worker posting or self-reposting callbacks never starve X11 input
  or expose dispatch.

## Application-context shutdown contract

Always call `XmCompletionChannelShutdown(channel)` on the owning Xt UI thread
before calling `XtDestroyApplicationContext(app)`:

1. `XmCompletionChannelShutdown()` marks the channel closed, detaches the
   `XtAppAddInput` source before closing the wakeup pipe descriptors, and
   discards all queued items on the UI thread via `destroy_result`.
2. Repeat calls to `XmCompletionChannelShutdown()` on the UI thread are
   idempotent and return `XmCOMPLETION_OK`; calling it from a non-UI thread
   returns `XmCOMPLETION_WRONG_THREAD` without touching Xt.
3. Worker threads that still hold `XmCompletionChannelRef(channel)` may safely
   continue calling `XmCompletionChannelPost()` (receiving
   `XmCOMPLETION_CLOSED`) and later release the final reference via
   `XmCompletionChannelUnref()` on a worker thread even after
   `XtDestroyApplicationContext()` has completed.

## Optional C++17 RAII wrappers (`<ckmotif++/motif_support.hpp>`)

When configured with `--enable-cxx-support`, `<ckmotif++/motif_support.hpp>`
provides thin C++17 RAII wrappers in `namespace motif` over `<Xm/Completion.h>`:

- `motif::completion_token` (`create()`, `cancel()`, `cancelled()`),
- `motif::completion_target` (`create(widget_ref)`, `invalidate()`, `alive()`, `widget()`),
- `motif::completion_channel` (`create(XtAppContext)`, `shutdown()`, `closed()`,
  `pending_count()`, `drain()`, and typed `post<T>()`).

`post<T>()` supports explicit or deduced payload types (including move-only
types such as `std::unique_ptr`), optional `completion_token` and
`completion_target` arguments, delivery handlers accepting `(motif::widget_ref,
T&&)` or `(T&&)`, and an optional `error_sink` exception barrier so C++
exceptions never unwind across Xt/Motif C frames. Ownership transfers
atomically on `XmCOMPLETION_OK`; rejected posts release the payload envelope
immediately on the caller without leaking.

## Validation

- Installed-prefix concurrency and race suite:
  `tests/automated/run-ui-completion.py` (`tests/automated/check-ui-completion.c`),
  covering 8-thread high-contention posting, in-flight cancellation races,
  widget retirement and Xt Phase-1 destroy/invalidate reentrancy, callback
  reentrancy (self-reposting fairness, nested `Drain`, mid-pass cancel/destroy,
  reentrant `Shutdown`+`Unref`), post-`XtDestroyApplicationContext` worker
  teardown, strict C++20 header inclusion, and non-threaded client linking.
- C++17 RAII consumer suite (normal and ASan+UBSan+LSan):
  `tests/automated/run-cpp-support-prototype.py` (`tests/cpp/support_lifecycle.cpp`).
- Source-contract guard: `tests/automated/check-ui-completion-contract.py`.
- Manual page: `XmCompletionChannel(3)` (`doc/man/man3/XmCompletionChannel.3`).
