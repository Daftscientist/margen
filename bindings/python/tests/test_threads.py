"""Threads and asyncio (docs/BINDINGS.md, section 18): any thread may call anything, callbacks run on the thread whose
call caused them, wrappers dropped on any thread are released, and the interpreter lock is free while a call waits.

Run with the rest: python3 -m unittest discover -s tests -v   (against the test double, or MARGEN_LIBRARY=libmargen).
Per-call costs are printed (and written to build/threads-cost.txt) so they are on record.
"""

import asyncio
import gc
import threading
import time
import unittest
from pathlib import Path

from test_dom import Common, _td, live_objects, margen


def in_threads(count, work):
    """Runs work(index) on `count` threads that start together; returns the list of results, raises the first failure."""
    start = threading.Barrier(count)
    results = [None] * count
    failures = []

    def run(index):
        try:
            start.wait()
            results[index] = work(index)
        except BaseException as error:   # noqa: BLE001 - reported on the main thread
            failures.append(error)

    threads = [threading.Thread(target=run, args=(index,)) for index in range(count)]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    if failures:
        raise failures[0]
    return results


class ConcurrentCallers(Common):
    def test_many_threads_build_one_document(self):
        document = margen.Window().document
        root = document.create_element("div")
        document.append_child(root)
        tokens = root.class_list

        def work(index):
            for n in range(40):
                child = document.create_element("p")
                child.set_attribute("data-owner", str(index))
                tokens.add(f"t{index}-{n}")
                root.append_child(child)
            return index

        in_threads(8, work)
        self.assertEqual(tokens.length, 8 * 40)
        self.assertEqual(len(tokens.value.split(" ")), 8 * 40)
        del tokens, root, document

    def test_a_failure_belongs_to_the_thread_that_made_the_call(self):
        document = margen.Window().document

        def work(index):
            try:
                document.create_element("not a name" + "!" * index)
            except margen.InvalidCharacterError as error:
                return error.name
            return None

        self.assertEqual(in_threads(6, work), ["InvalidCharacterError"] * 6)
        del document

    def test_a_window_made_on_one_thread_is_used_and_dropped_on_others(self):
        made = []
        thread = threading.Thread(target=lambda: made.append(margen.Window()))
        thread.start()
        thread.join()
        window = made.pop()
        self.assertEqual(window.document.create_element("div").tag_name, "DIV")
        holder = [window]
        del window
        thread = threading.Thread(target=holder.clear)
        thread.start()
        thread.join()
        self.assertEqual(live_objects(), 0)


class Callbacks(Common):
    def test_a_listener_runs_on_the_thread_that_dispatched(self):
        document = margen.Window().document
        target = document.create_element("div")
        heard = []
        target.add_event_listener("ping", margen.EventListener(lambda event: heard.append(threading.get_ident())))

        def work(index):
            target.dispatch_event(margen.Event("ping"))
            return threading.get_ident()

        main = threading.get_ident()
        target.dispatch_event(margen.Event("ping"))
        idents = in_threads(3, work)
        self.assertEqual(sorted(heard), sorted([main] + idents))
        del target, document

    def test_a_listener_may_call_the_library_again(self):
        document = margen.Window().document
        target = document.create_element("div")
        document.append_child(target)
        tokens = target.class_list
        counter = []

        def on_ping(event):
            counter.append(1)
            tokens.add(f"heard{len(counter)}")   # a call from inside a callback, on the calling thread

        target.add_event_listener("ping", margen.EventListener(on_ping))
        in_threads(4, lambda index: [target.dispatch_event(margen.Event("ping")) for _ in range(10)])
        self.assertEqual(len(counter), 40)
        self.assertEqual(tokens.length, 40)
        del tokens, target, document

    def test_a_batch_runs_on_the_document_thread(self):
        window = margen.Window()
        where = []
        element = window.batch(lambda document: (where.append(threading.get_ident()), document.create_element("b"))[1])
        self.assertNotEqual(where[0], threading.get_ident(), "the batch ran on the engine's thread")
        self.assertEqual(element.tag_name, "B")
        with self.assertRaises(ZeroDivisionError):
            window.batch(lambda document: 1 / 0)
        del element, window


class Finalizers(Common):
    def test_wrappers_dropped_on_other_threads_are_released(self):
        document = margen.Window().document
        wrappers = [document.create_element("span") for _ in range(50)]
        self.assertEqual(live_objects(), 51)
        halves = [wrappers[:25], wrappers[25:]]
        wrappers.clear()
        in_threads(2, lambda index: (halves[index].clear(), gc.collect()))
        self.assertEqual(live_objects(), 1)
        del document

    def test_wrappers_in_a_reference_cycle_are_released_by_the_collector(self):
        document = margen.Window().document
        cycle = {"element": document.create_element("div")}
        cycle["self"] = cycle
        del cycle
        gc.collect()
        self.assertEqual(live_objects(), 1)
        del document

    def test_the_collector_queues_releases_and_the_next_call_makes_them(self):
        document = margen.Window().document
        gc.disable()
        try:
            cycle = {"element": document.create_element("div")}
            cycle["self"] = cycle
            del cycle
            gc.collect()
            self.assertEqual(_td.margen_testing_live_objects(), 2, "the collection made no call")
        finally:
            gc.enable()
        self.assertIsNone(document.first_child)
        self.assertEqual(_td.margen_testing_live_objects(), 1, "the next call released what the collection found")
        del document

    def test_a_collection_under_a_lock_does_not_wait_for_a_listener_that_wants_the_lock(self):
        """The engine waits for a listener, the listener for a lock, and the holder of the lock is collecting garbage
        that holds wrappers: the collection must not wait for the engine."""
        document = margen.Window().document
        target = document.create_element("div")
        lock = threading.Lock()
        inside_listener = threading.Event()

        def listener(event):
            inside_listener.set()
            with lock:
                pass

        target.add_event_listener("ping", margen.EventListener(listener))
        dispatcher = threading.Thread(target=lambda: target.dispatch_event(margen.Event("ping")), daemon=True)

        def collect_while_holding_the_lock():
            with lock:
                dispatcher.start()
                inside_listener.wait(30)
                gc.collect()

        gc.disable()
        try:
            cycle = {"element": document.create_element("p")}
            cycle["self"] = cycle
            del cycle
            holder = threading.Thread(target=collect_while_holding_the_lock, daemon=True)
            holder.start()
            holder.join(60)
            self.assertFalse(holder.is_alive(), "the collection waited for the engine: deadlock")
            dispatcher.join(60)
            self.assertFalse(dispatcher.is_alive())
        finally:
            gc.enable()
        del target, document


class Interpreter(Common):
    def test_the_interpreter_lock_is_free_while_a_call_waits(self):
        """While one thread's call is handed over and waits, plain Python threads keep running."""
        document = margen.Window().document
        element = document.create_element("div")
        counted = [0]
        stop = threading.Event()

        def count():
            while not stop.is_set():
                counted[0] += 1

        counter = threading.Thread(target=count)
        counter.start()
        started = time.perf_counter()
        for n in range(2000):
            element.set_attribute("a", str(n))
        elapsed = time.perf_counter() - started
        stop.set()
        counter.join()
        self.assertGreater(counted[0], 1000, f"the counting thread ran only {counted[0]} times in {elapsed:.3f}s")
        del element, document

    def test_asyncio_tasks_share_one_document(self):
        window = margen.Window()
        document = window.document

        async def main():
            async def task(index):
                element = await asyncio.get_running_loop().run_in_executor(None, document.create_element, "li")
                element.id = f"task{index}"
                return element.id

            ids = await asyncio.gather(*[task(index) for index in range(20)])
            self.assertEqual(ids, [f"task{index}" for index in range(20)])
            made = await window.batch_async(lambda d: [d.create_element("u") for _ in range(100)])
            self.assertEqual(len(made), 100)
            return made

        made = asyncio.run(main())
        del made, document, window


class AsyncVariants(Common):
    """The `_async` variants and `margen.run_async`: for asyncio programs, calls that run on a thread of the library's own
    while the event loop goes on."""

    def test_an_async_variant_returns_the_result_and_a_failure_raises(self):
        document = margen.Window().document

        async def main():
            element = await document.create_element_async("section")
            await element.set_attribute_async("data-x", "héllo")
            self.assertEqual(await element.get_attribute_async("data-x"), "héllo")
            self.assertIsNone(await element.get_attribute_async("missing"))
            with self.assertRaises(margen.InvalidCharacterError) as raised:
                await document.create_element_async("two words")
            self.assertEqual(raised.exception.name, "InvalidCharacterError")
            self.assertEqual((await document.create_element_async("div")).tag_name, "DIV", "the queue goes on after a failure")

        asyncio.run(main())
        del document

    def test_calls_run_in_the_order_they_were_started(self):
        document = margen.Window().document
        classes = document.create_element("div").class_list

        async def main():
            await asyncio.gather(*[classes.add_async(f"t{n}") for n in range(200)])

        asyncio.run(main())
        self.assertEqual(classes.value, " ".join(f"t{n}" for n in range(200)))
        del classes, document

    def test_batch_async_takes_its_turn_with_the_other_async_calls(self):
        window = margen.Window()
        classes = window.document.create_element("div").class_list

        async def main():
            first = [classes.add_async(f"a{n}") for n in range(50)]
            batch = window.batch_async(lambda document: classes.add("batch"))
            last = classes.add_async("last")
            await asyncio.gather(*first, batch, last)

        asyncio.run(main())
        self.assertEqual(classes.value.split(), [f"a{n}" for n in range(50)] + ["batch", "last"])
        del classes, window

    def test_the_event_loop_goes_on_while_the_calls_run(self):
        document = margen.Window().document
        classes = document.create_element("div").class_list
        ticks = [0]

        async def main():
            async def ticker():
                while True:
                    ticks[0] += 1
                    await asyncio.sleep(0)

            task = asyncio.ensure_future(ticker())
            for batch in range(5):
                await asyncio.gather(*[classes.add_async(f"b{batch}-{n}") for n in range(40)])
            task.cancel()

        asyncio.run(main())
        self.assertEqual(len(classes.value.split()), 200)
        self.assertGreater(ticks[0], 5, "the loop's other tasks ran between the calls")
        del classes, document

    def test_run_async_runs_a_function_on_the_librarys_thread(self):
        document = margen.Window().document
        seen = {}

        async def main():
            target = document.create_element("p")

            def listener(event):
                seen["listener"] = threading.get_ident()

            target.add_event_listener("ping", margen.EventListener(listener))
            seen["worker"] = await margen.run_async(threading.get_ident)
            self.assertTrue(await target.dispatch_event_async(margen.Event("ping")))
            count = await margen.run_async(lambda: [target.class_list.add(f"c{n}") for n in range(100)] and target.class_list.length)
            self.assertEqual(count, 100)
            with self.assertRaises(ZeroDivisionError):
                await margen.run_async(lambda: 1 / 0)

        asyncio.run(main())
        self.assertEqual(seen["listener"], seen["worker"], "a listener runs on the thread that made the call")
        self.assertNotEqual(seen["worker"], threading.get_ident())
        del document


class Cost(Common):
    def test_what_a_call_costs_on_and_off_the_document_thread(self):
        window = margen.Window()
        element = window.document.create_element("div")
        calls = 3000

        def per_call(function):
            function()
            started = time.perf_counter_ns()
            for _ in range(calls):
                function()
            return (time.perf_counter_ns() - started) / calls

        other = per_call(lambda: element.tag_name)
        on = window.batch(lambda document: per_call(lambda: element.tag_name))
        line = f"python per call, element.tag_name: {on:.0f} ns on the document thread (inside batch), {other:.0f} ns from another thread"
        print("\n" + line)
        out = Path(__file__).resolve().parents[1] / "build" / "threads-cost.txt"
        out.parent.mkdir(exist_ok=True)
        out.write_text(line + "\n", encoding="utf-8")
        self.assertLess(other, 1_000_000)
        del element, window


if __name__ == "__main__":
    unittest.main()
