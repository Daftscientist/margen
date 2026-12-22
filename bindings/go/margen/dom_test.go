package margen_test

// Tests of the Go package against the C test double (bindings/testdouble), which stands in for the real library.
// Run them with test/run.sh from bindings/go: it builds the test double and sets the cgo flags.
//
// The engine is single threaded and Go moves goroutines between threads, so every call into the library is made on one
// goroutine that is locked to its thread (documentThread below), the way an application would do it.

import (
	"errors"
	"fmt"
	"runtime"
	"sync/atomic"
	"testing"
	"time"

	"github.com/Daftscientist/margen/bindings/go/margen"
	"github.com/Daftscientist/margen/bindings/go/margen/internal/testdouble"
)

var documentThread = make(chan func())

func init() {
	go func() {
		runtime.LockOSThread()
		for body := range documentThread {
			body()
		}
	}()
}

// onDocumentThread runs body on the document thread and waits for it. A panic in body fails the test.
func onDocumentThread(t *testing.T, body func()) {
	t.Helper()
	failure := make(chan any)
	documentThread <- func() {
		defer func() { failure <- recover() }()
		body()
	}
	if value := <-failure; value != nil {
		t.Fatalf("%v", value)
	}
}

// must stops the test on an error. It panics, which onDocumentThread turns into a failure on the test's goroutine.
func must[T any](value T, err error) T {
	if err != nil {
		panic(err)
	}
	return value
}

func ok(err error) {
	if err != nil {
		panic(err)
	}
}

// settle collects garbage until the engine has `want` live objects. Go releases an object when the garbage collector
// has found its wrapper unreachable and run its finalizer, which queues the release; draining the queue runs it.
func settle(t *testing.T, want int, what string) {
	t.Helper()
	got := -1
	for attempt := 0; attempt < 200; attempt++ {
		runtime.GC()
		time.Sleep(5 * time.Millisecond)
		onDocumentThread(t, margen.DrainReleaseQueue)
		if got = testdouble.LiveObjects(); got == want {
			return
		}
	}
	t.Fatalf("%s: %d live engine objects, want %d", what, got, want)
}

// leakCheck is deferred at the start of a test: the engine must hold nothing before it and nothing after.
func leakCheck(t *testing.T) {
	t.Helper()
	settle(t, 0, "objects left over from an earlier test")
	t.Cleanup(func() {
		settle(t, 0, "this test leaked objects")
		if n := testdouble.LiveStrings(); n != 0 {
			t.Errorf("this test leaked %d strings", n)
		}
		if n := testdouble.WrongThreadCalls(); n != 0 {
			t.Errorf("%d calls were made off the document thread", n)
		}
	})
}

func equal[T comparable](t *testing.T, got, want T, what string) {
	t.Helper()
	if got != want {
		t.Errorf("%s: got %v, want %v", what, got, want)
	}
}

func TestABIVersion(t *testing.T) {
	equal(t, margen.ABIVersion, 1, "ABI version")
}

func TestCreateAndNavigate(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		equal(t, div.TagName(), "DIV", "tag name")
		equal(t, div.FirstChild() == nil, true, "no child yet")
		same := must(document.AppendChild(div))
		equal(t, same.Equals(div), true, "AppendChild returns the same object")
		equal(t, same == &div.Node, false, "as a second wrapper")
		equal(t, must(document.HasChildNodes()), true, "has a child")
		equal(t, document.FirstChild().Equals(div), true, "first child")
	})
}

func TestHandlesAreReleasedWhenCollected(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		must(document.CreateElement("div", nil))
		equal(t, testdouble.LiveObjects(), 2, "document and element")
	})
	settle(t, 0, "the wrappers are unreachable now")
}

func TestTheTreeKeepsChildrenAlive(t *testing.T) {
	leakCheck(t)
	var child *margen.Node
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		must(document.AppendChild(must(document.CreateElement("p", nil))))
		child = document.FirstChild()
	})
	settle(t, 1, "the wrapper alone keeps the detached element alive: the document owned it, nothing else did")
	onDocumentThread(t, func() { equal(t, child.NodeName(), "P", "node name") })
	child = nil
}

func TestDowncastAndUpcast(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		element := must(document.CreateElement("span", nil))
		asNode := must(document.AppendChild(element))
		again := margen.ElementFrom(asNode)
		equal(t, again != nil, true, "the node is an element")
		equal(t, again.TagName(), "SPAN", "tag name")
		equal(t, margen.ElementFrom(document) == nil, true, "a document is not an element")
		equal(t, margen.DocumentFrom(document) != nil, true, "a document is a document")
		// An Element is a Node and an EventTarget: it can be passed anywhere those are taken, and has their members.
		var target margen.EventTargetLike = element
		equal(t, target.AsEventTarget().Equals(element), true, "upcast keeps identity")
		equal(t, element.NodeName(), "SPAN", "a Node member, through an Element")
		equal(t, margen.NodeFrom(element) != nil, true, "an element is a node")
	})
}

func TestNilIsNotAnObject(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		defer func() {
			equal(t, recover() != nil, true, "a nil argument panics with a clear message")
		}()
		document.AppendChild(nil)
	})
}

func TestStringsRoundTripUTF8(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		div := must(must(margen.NewDocument(nil)).CreateElement("div", nil))
		text := "héllo 世界 \U0001F600"
		ok(div.SetId(text))
		equal(t, div.Id(), text, "id")
		ok(div.SetAttribute("data-x", ""))
		value := must(div.GetAttribute("data-x"))
		equal(t, value != nil && *value == "", true, "empty is not null")
		missing := must(div.GetAttribute("missing"))
		equal(t, missing == nil, true, "null string")
		ok(div.SetAttribute("Title", "t"))
		title := must(div.GetAttribute("TITLE"))
		equal(t, title != nil && *title == "t", true, "attribute names are case-insensitive")
	})
}

func TestStringsArePassedWithTheirLength(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		must(document.CreateElement("a", nil))
		// The test double checks every byte of a name. If the binding stopped at the NUL ("a") this would succeed.
		_, err := document.CreateElement("a\x00b", nil)
		equal(t, errors.Is(err, margen.ErrInvalidCharacter), true, "a NUL inside a name is rejected")
	})
}

func TestSequencesOfStrings(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		div := must(must(margen.NewDocument(nil)).CreateElement("div", nil))
		classes := div.ClassList()
		ok(classes.Add("a", "b", "a"))
		equal(t, classes.Value(), "a b", "value")
		equal(t, classes.Length(), uint32(2), "length")
		ok(classes.Add())
		class := must(div.GetAttribute("class"))
		equal(t, class != nil && *class == "a b", true, "the list is a live view of the attribute")
	})
}

func TestErrors(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		_, err := document.CreateElement("not a name", nil)
		var exception *margen.DOMException
		equal(t, errors.As(err, &exception), true, "a *DOMException")
		equal(t, errors.Is(err, margen.ErrInvalidCharacter), true, "errors.Is by code")
		equal(t, errors.Is(err, margen.ErrNotFound), false, "and not by another code")
		equal(t, exception.Code, 5, "code")
		equal(t, exception.Name, "InvalidCharacterError", "name")
		equal(t, exception.Message, "The string contains invalid characters.", "message")
		equal(t, err.Error(), "InvalidCharacterError: The string contains invalid characters.", "text")

		parent := must(document.CreateElement("div", nil))
		child := must(document.CreateElement("div", nil))
		must(parent.AppendChild(child))
		_, err = child.AppendChild(parent)
		equal(t, errors.Is(err, margen.ErrHierarchyRequest), true, "hierarchy request")

		err = must(document.CreateElement("p", nil)).ClassList().Add("")
		equal(t, errors.Is(err, margen.ErrSyntax), true, "syntax error")
	})
}

func TestAFailedCallChangesNothing(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		classes := must(must(margen.NewDocument(nil)).CreateElement("div", nil)).ClassList()
		ok(classes.Add("ok"))
		err := classes.Add("fine", "has space")
		equal(t, errors.Is(err, margen.ErrInvalidCharacter), true, "rejected")
		equal(t, classes.Value(), "ok", "unchanged")
	})
}

func TestDictionaries(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		plain := must(margen.NewEvent("click", nil))
		equal(t, plain.Bubbles(), false, "no dictionary: the defaults")
		bubbling := must(margen.NewEvent("click", &margen.EventInit{Bubbles: true}))
		equal(t, bubbling.Bubbles(), true, "bubbles")
		equal(t, bubbling.Type(), "click", "type")
		defaults := margen.DefaultAddEventListenerOptions()
		equal(t, defaults.Passive == nil, true, "passive has no default")
		equal(t, defaults.Once, false, "once defaults to false")
	})
}

func TestUnionsTakeADictionaryABooleanOrNothing(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		var calls []string
		listener := margen.NewEventListener(func(event *margen.Event) { calls = append(calls, event.Type()) })
		ok(div.AddEventListener("a", listener, margen.AddEventListenerOptions{Once: true}))
		ok(div.AddEventListener("b", listener, margen.AddEventListenerOptionsOrBoolBool(true)))
		ok(div.AddEventListener("c", listener, nil))
		ok(div.AddEventListener("d", nil, nil))
		for _, name := range []string{"a", "a", "b"} {
			must(div.DispatchEvent(must(margen.NewEvent(name, nil))))
		}
		equal(t, fmt.Sprint(calls), "[a b]", "'a' was once; 'b' ran once")
	})
}

func TestTheListenerReceivesTheEvent(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		var seen []string
		// The function must not hold div: the engine keeps the function alive as long as div lives, so the pair would
		// never be freed (docs/BINDINGS.md section 2). It gets the target from the event instead.
		ok(div.AddEventListener("click", margen.NewEventListener(func(event *margen.Event) {
			seen = append(seen, event.Type(), fmt.Sprint(event.CurrentTarget() != nil))
		}), nil))
		handled := must(div.DispatchEvent(must(margen.NewEvent("click", nil))))
		equal(t, handled, true, "not cancelled")
		equal(t, fmt.Sprint(seen), "[click true]", "what the listener saw")
	})
}

func TestAnEventMayBeKeptAfterTheCallback(t *testing.T) {
	leakCheck(t)
	var kept *margen.Event
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		ok(div.AddEventListener("x", margen.NewEventListener(func(event *margen.Event) { kept = event }), nil))
		must(div.DispatchEvent(must(margen.NewEvent("x", nil))))
		equal(t, kept.Type(), "x", "the wrapper holds a reference of its own")
	})
	kept = nil
}

func TestAPanicInAListenerIsReportedAndDispatchGoesOn(t *testing.T) {
	leakCheck(t)
	var reported []any
	margen.SetCallbackPanicHandler(func(value any) { reported = append(reported, value) })
	defer margen.SetCallbackPanicHandler(nil)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		var order []string
		ok(div.AddEventListener("x", margen.NewEventListener(func(*margen.Event) {
			order = append(order, "bad")
			panic("boom")
		}), nil))
		ok(div.AddEventListener("x", margen.NewEventListener(func(*margen.Event) { order = append(order, "good") }), nil))
		must(div.DispatchEvent(must(margen.NewEvent("x", nil))))
		equal(t, fmt.Sprint(order), "[bad good]", "the second listener still ran")
	})
	equal(t, fmt.Sprint(reported), "[boom]", "the panic was reported")
}

// finalizable is big enough to be allocated on its own: Go may never run the finalizer of a tiny allocation.
type finalizable struct{ _ [64]byte }

func TestTheCallbackIsFreedWithTheListener(t *testing.T) {
	leakCheck(t)
	var freed atomic.Bool
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		marker := new(finalizable)
		runtime.SetFinalizer(marker, func(*finalizable) { freed.Store(true) })
		ok(div.AddEventListener("x", margen.NewEventListener(func(*margen.Event) { _ = marker }), nil))
	})
	// Dropping the target dropped the listener; the engine then freed the user data, and with it the function and the
	// marker it held.
	settle(t, 0, "the target and its listener are unreachable now")
	for attempt := 0; attempt < 100 && !freed.Load(); attempt++ {
		runtime.GC()
		time.Sleep(5 * time.Millisecond)
	}
	equal(t, freed.Load(), true, "the function was released with the listener")
}

func TestAListenerMayChangeTheTree(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		div := must(document.CreateElement("div", nil))
		ok(div.AddEventListener("x", margen.NewEventListener(func(event *margen.Event) {
			target := margen.NodeFrom(event.CurrentTarget())
			must(target.AppendChild(must(document.CreateElement("i", nil))))
		}), nil))
		must(div.DispatchEvent(must(margen.NewEvent("x", nil))))
		equal(t, must(div.HasChildNodes()), true, "the listener added a child")
	})
}

func TestAReleaseOnAnotherThreadIsQueuedThenRunOnTheDocumentThread(t *testing.T) {
	leakCheck(t)
	onDocumentThread(t, func() {
		document := must(margen.NewDocument(nil))
		must(document.CreateElement("div", nil))
	})
	// The finalizer runs on a goroutine of the runtime's, not on the document thread: it must queue the release.
	deadline := time.Now().Add(5 * time.Second)
	for testdouble.PendingReleases() == 0 && time.Now().Before(deadline) {
		runtime.GC()
		time.Sleep(5 * time.Millisecond)
	}
	if testdouble.PendingReleases() == 0 && testdouble.LiveObjects() != 0 {
		t.Fatalf("nothing was queued, but %d objects are alive", testdouble.LiveObjects())
	}
	onDocumentThread(t, margen.DrainReleaseQueue)
	equal(t, testdouble.PendingReleases(), 0, "the queue is empty after draining")
}
