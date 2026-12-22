//go:build testdouble && linux

package margen_test

// Calls from many goroutines (docs/BINDINGS.md, section 18). None of these tests locks a goroutine to its thread or
// has a document goroutine: Go may run each call on any OS thread, and the package must give the same answers.
//
// Against the test double, which lets one thread in at a time, these show that the package itself holds no thread rule:
// nothing in it assumes a goroutine stays on a thread between a call and the read of its error, a listener runs on the
// goroutine that caused it, and finalizers release without a queue. The same tests run against the real library's
// engine thread in the engine run (bindings/conformance/run-engine.sh).

import (
	"errors"
	"fmt"
	"runtime"
	"sync"
	"sync/atomic"
	"syscall"
	"testing"
	"time"

	"github.com/Daftscientist/margen/bindings/go/margen"
	"github.com/Daftscientist/margen/bindings/go/margen/internal/testdouble"
)

// inParallel runs body on `count` goroutines, each given its index, and waits for all of them.
func inParallel(count int, body func(index int)) {
	var wait sync.WaitGroup
	wait.Add(count)
	for index := 0; index < count; index++ {
		go func(index int) {
			defer wait.Done()
			body(index)
		}(index)
	}
	wait.Wait()
}

func TestManyGoroutinesUseOneDocument(t *testing.T) {
	leakCheck(t)
	const goroutines, perGoroutine = 16, 100
	func() {
		document := must(newDocument())
		root := must(document.CreateElement("div", nil))
		tokens := root.ClassList()
		var wrong atomic.Int64
		inParallel(goroutines, func(g int) {
			for n := 0; n < perGoroutine; n++ {
				child := must(document.CreateElement("span", nil))
				ok(child.SetAttribute("data-from", fmt.Sprint(g)))
				must(root.AsNode().AppendChild(child))
				ok(tokens.Add(fmt.Sprintf("g%d-n%d", g, n)))
				if got := must(child.GetAttribute("data-from")); got == nil || *got != fmt.Sprint(g) {
					wrong.Add(1)
				}
			}
		})
		equal(t, wrong.Load(), int64(0), "attributes read back wrong")
		equal(t, int(tokens.Length()), goroutines*perGoroutine, "every class name was added once")
	}()
	settle(t, 0, "every wrapper was released")
}

func TestAFailureReadsItsOwnErrorOnWhicheverThreadRunsIt(t *testing.T) {
	leakCheck(t)
	document := must(newDocument())
	tokens := must(document.CreateElement("div", nil)).ClassList()
	var wrong atomic.Int64
	inParallel(16, func(g int) {
		for n := 0; n < 200; n++ {
			// Two different failures, so a message read from another call's error would show.
			var err error
			var want string
			if (g+n)%2 == 0 {
				_, err = document.CreateElement("two words", nil)
				want = "InvalidCharacterError"
			} else {
				err = tokens.Add("")
				want = "SyntaxError"
			}
			var dom *margen.DOMException
			if !errors.As(err, &dom) || dom.Name != want {
				wrong.Add(1)
			}
			runtime.Gosched() // gives the scheduler the chance to move goroutines between threads
		}
	})
	equal(t, wrong.Load(), int64(0), "calls that read another call's error")
}

func TestAListenerRunsOnTheGoroutineThatCausedIt(t *testing.T) {
	leakCheck(t)
	document := must(newDocument())
	var wrong atomic.Int64
	inParallel(8, func(g int) {
		runtime.LockOSThread() // only so the test can name the thread; the package does not need it
		defer runtime.UnlockOSThread()
		caller := syscall.Gettid()
		target := must(document.CreateElement("p", nil))
		var heard atomic.Int64
		ok(target.AddEventListener("ping", margen.NewEventListener(func(event *margen.Event) {
			heard.Add(1)
			if syscall.Gettid() != caller {
				wrong.Add(1)
			}
			// A call from inside the listener goes through the same path and succeeds. (The listener finds its target
			// through the event: holding `target` here would make a cycle that nothing frees, docs/BINDINGS.md section 2.)
			ok(margen.ElementFrom(event.CurrentTarget()).SetId(fmt.Sprintf("heard-%d", g)))
		}), nil))
		for n := 0; n < 50; n++ {
			must(target.DispatchEvent(must(margen.NewEvent("ping", nil))))
		}
		equal(t, heard.Load(), int64(50), "the listener ran for each dispatch")
		equal(t, target.Id(), fmt.Sprintf("heard-%d", g), "the call from the listener took effect")
	})
	equal(t, wrong.Load(), int64(0), "listeners that ran on another thread than the dispatching goroutine's")
}

func TestFinalizersOnTheRuntimesGoroutineReleaseWithoutAQueue(t *testing.T) {
	leakCheck(t)
	inParallel(4, func(g int) {
		document := must(newDocument())
		for n := 0; n < 250; n++ {
			must(document.CreateElement("i", nil))
		}
	})
	settle(t, 0, "all 1,004 objects were released by finalizers")
	equal(t, testdouble.PendingReleases(), 0, "nothing was queued")
}

func TestWhatACallCostsOnALockedGoroutineAndOnAFreeOne(t *testing.T) {
	leakCheck(t)
	document := must(newDocument())
	element := must(document.CreateElement("div", nil))
	const calls = 20000
	timed := func(body func()) float64 {
		best := 0.0
		for round := 0; round < 3; round++ {
			started := time.Now()
			body()
			each := float64(time.Since(started).Nanoseconds()) / calls
			if round == 0 || each < best {
				best = each
			}
		}
		return best
	}
	read := func() {
		for n := 0; n < calls; n++ {
			_ = element.TagName()
		}
	}
	var locked float64
	done := make(chan struct{})
	go func() {
		runtime.LockOSThread()
		defer runtime.UnlockOSThread()
		locked = timed(read)
		close(done)
	}()
	<-done
	free := timed(read)
	fmt.Printf("cost go element.TagName: %.0f ns on a locked goroutine, %.0f ns on a free one\n", locked, free)
}
