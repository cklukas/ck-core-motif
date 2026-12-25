/* Installed-prefix consumer proof for the WP-08 C++ support prototype. */
#include <ckmotif++/motif_support.hpp>

#include <Xm/Label.h>
#include <Xm/PushB.h>

#include <atomic>
#include <cassert>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

int main(int argc, char **argv)
{
    XtAppContext app = nullptr;
    Widget shell = XtVaAppInitialize(&app, const_cast<char *>("CppSupport"),
                                     nullptr, 0, &argc, argv, nullptr,
                                     XmNwidth, 320, XmNheight, 160, nullptr);
    assert(shell != nullptr);

    Widget label = XtVaCreateManagedWidget("label", xmLabelWidgetClass, shell,
                                          nullptr);
    Widget button = XtVaCreateManagedWidget("button", xmPushButtonWidgetClass,
                                            shell, nullptr);
    XtRealizeWidget(shell);

    motif::string original = motif::string::localized("C++ label");
    motif::string copied(original);
    motif::string moved(std::move(copied));
    assert(original && moved && !copied);

    motif::args values;
    values.add(XmNlabelString, moved.get());
    assert(values.size() == 1);
    values.apply([&](Arg *native, Cardinal count) {
        assert(native != nullptr && count == 1);
        XtSetValues(label, native, count);
    });

    bool sealed = false;
    try {
        values.add(XmNwidth, static_cast<Dimension>(120));
    } catch (const std::logic_error &) {
        sealed = true;
    }
    assert(sealed);

    motif::widget_ref view(label);
    assert(view && view.get() == label);

    unsigned callback_calls = 0;
    std::exception_ptr captured;
    {
        motif::callback_connection connection = motif::callback_connection::connect(
            motif::widget_ref(button), XmNactivateCallback,
            [&](motif::widget_ref callback_widget, XtPointer) {
                assert(callback_widget.get() == button);
                ++callback_calls;
                throw std::runtime_error("callback failure");
            },
            [&](std::exception_ptr error) { captured = error; });
        assert(connection.connected());
        motif::callback_connection moved_connection(std::move(connection));
        assert(!connection.connected() && moved_connection.connected());
        XtCallCallbacks(button, XmNactivateCallback, nullptr);
        XtCallCallbacks(button, XmNactivateCallback, nullptr);
        assert(callback_calls == 2 && captured != nullptr);

        XtDestroyWidget(button);
        assert(!moved_connection.connected());
        moved_connection.reset();
    }

    Widget second = XtVaCreateManagedWidget("second", xmPushButtonWidgetClass,
                                           shell, nullptr);
    motif::callback_connection second_connection =
        motif::callback_connection::connect(
            motif::widget_ref(second), XmNactivateCallback,
            [](motif::widget_ref, XtPointer) {});
    assert(second_connection.connected());
    second_connection.reset();
    assert(!second_connection.connected());
    XtDestroyWidget(second);

    /* WP-14 C++17 RAII completion wrappers. */
    {
        const std::thread::id ui_thread_id = std::this_thread::get_id();
        motif::completion_channel channel = motif::completion_channel::create(app);
        assert(channel && !channel.closed() && channel.pending_count() == 0);

        Widget target_label = XtVaCreateManagedWidget(
            "completionLabel", xmLabelWidgetClass, shell, nullptr);
        motif::completion_target target =
            motif::completion_target::create(motif::widget_ref(target_label));
        motif::completion_token token = motif::completion_token::create();
        assert(target && target.alive() && target.widget().get() == target_label);
        assert(token && !token.cancelled());

        /* 1. Worker thread posting explicit post<T>() and move-only payloads. */
        std::string delivered_text;
        int delivered_unique = 0;
        std::atomic<bool> worker_ok{false};
        std::thread worker([channel_copy = channel, token_copy = token,
                            target_copy = target, target_label,
                            &delivered_text, &delivered_unique,
                            &worker_ok, ui_thread_id]() {
            XmCompletionStatus s1 = channel_copy.post<std::string>(
                token_copy, target_copy, std::string("from-worker"),
                [ui_thread_id, target_label, &delivered_text](
                    motif::widget_ref w, std::string &&msg) {
                    assert(std::this_thread::get_id() == ui_thread_id);
                    assert(w && w.get() == target_label);
                    delivered_text = std::move(msg);
                });
            auto unique_payload = std::make_unique<int>(42);
            XmCompletionStatus s2 = channel_copy.post(
                std::move(unique_payload),
                [ui_thread_id, &delivered_unique](std::unique_ptr<int> &&ptr) {
                    assert(std::this_thread::get_id() == ui_thread_id);
                    assert(ptr != nullptr && *ptr == 42);
                    delivered_unique = *ptr;
                });
            worker_ok.store(s1 == XmCOMPLETION_OK && s2 == XmCOMPLETION_OK);
        });
        worker.join();
        assert(worker_ok.load());
        assert(channel.pending_count() == 2);
        Cardinal drained = channel.drain();
        assert(drained == 2);
        assert(delivered_text == "from-worker" && delivered_unique == 42);

        /* 2. Cancellation discards queued payload exclusively on UI thread. */
        struct DestroyTracker {
            std::thread::id expected;
            int *destroys;
            DestroyTracker(std::thread::id id, int *c) : expected(id), destroys(c) {}
            DestroyTracker(DestroyTracker &&o) noexcept
                : expected(o.expected), destroys(o.destroys) { o.destroys = nullptr; }
            DestroyTracker(const DestroyTracker &) = delete;
            ~DestroyTracker() {
                if (destroys != nullptr) {
                    assert(std::this_thread::get_id() == expected);
                    ++(*destroys);
                }
            }
        };
        int tracker_destroys = 0;
        bool cancelled_delivered = false;
        XmCompletionStatus s3 = channel.post(
            token, DestroyTracker(ui_thread_id, &tracker_destroys),
            [&](DestroyTracker &&) { cancelled_delivered = true; });
        assert(s3 == XmCOMPLETION_OK);
        token.cancel();
        assert(token.cancelled());
        assert(channel.drain() == 1);
        assert(!cancelled_delivered && tracker_destroys == 1);

        /* Posting with an already-cancelled token returns XmCOMPLETION_CANCELLED
         * and releases the envelope immediately on the caller thread without leak. */
        int post_rejected_destroys = 0;
        XmCompletionStatus s4 = channel.post(
            token, DestroyTracker(ui_thread_id, &post_rejected_destroys),
            [&](DestroyTracker &&) { assert(false); });
        assert(s4 == XmCOMPLETION_CANCELLED && post_rejected_destroys == 1);

        /* 3. Target widget destruction retires queued completions without leak. */
        int retired_destroys = 0;
        bool retired_delivered = false;
        XmCompletionStatus s5 = channel.post(
            target, DestroyTracker(ui_thread_id, &retired_destroys),
            [&](motif::widget_ref, DestroyTracker &&) { retired_delivered = true; });
        assert(s5 == XmCOMPLETION_OK);
        XtDestroyWidget(target_label);
        assert(!target.alive() && !target.widget());
        assert(channel.drain() == 1);
        assert(!retired_delivered && retired_destroys == 1);

        /* 4. Exception barrier catches delivery exceptions and routes to sink. */
        std::exception_ptr delivery_error;
        XmCompletionStatus s6 = channel.post<int>(
            99,
            [](int &&) { throw std::runtime_error("delivery boom"); },
            [&](std::exception_ptr err) { delivery_error = err; });
        assert(s6 == XmCOMPLETION_OK);
        assert(channel.drain() == 1 && delivery_error != nullptr);

        /* 5. Shutdown closes channel; worker copy observes CLOSED and unrefs safely. */
        motif::completion_channel worker_channel = channel;
        assert(channel.shutdown() == XmCOMPLETION_OK);
        assert(channel.closed());
        std::atomic<bool> closed_ok{false};
        std::thread post_closed([ch = std::move(worker_channel), &closed_ok]() {
            XmCompletionStatus st = ch.post<int>(7, [](int &&) {});
            closed_ok.store(st == XmCOMPLETION_CLOSED);
        });
        post_closed.join();
        assert(closed_ok.load());
    }

    XtDestroyWidget(shell);
    XtDestroyApplicationContext(app);
    std::cout << "PASS C++ support prototype: XmString, args, widget_ref, "
                 "callback exception barrier, destruction ordering and "
                 "WP-14 completion wrappers\n";
    return 0;
}
