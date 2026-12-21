package margen_test

// Runs the shared conformance suite (bindings/conformance/cases.json) against the Go package.
//
// The suite lists what every language binding must do; this file is Go's half: it reads the cases and carries out each
// step with the Go API. The vocabulary is described in bindings/conformance/README.md. The result of every case is
// written to the file named by MARGEN_CONFORMANCE_REPORT (default: build/conformance.txt next to go.mod), which
// bindings/conformance/check.py reads. Run it with test/run.sh from bindings/go.
//
// Every case runs on the document goroutine (documentThread in dom_test.go), as an application would use the package.

import (
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"reflect"
	"runtime"
	"strings"
	"sync/atomic"
	"testing"
	"time"

	"github.com/Daftscientist/margen/bindings/go/margen"
	"github.com/Daftscientist/margen/bindings/go/margen/internal/testdouble"
)

const language = "go"

type suite struct {
	Cases []conformanceCase `json:"cases"`
}

type conformanceCase struct {
	ID            string            `json:"id"`
	NotApplicable map[string]string `json:"notApplicable"`
	Steps         []map[string]any  `json:"steps"`
}

// scenario is the state of one case: its variables, what its listeners logged, and the panics that were reported.
type scenario struct {
	vars          map[string]any
	log           []any
	errors        []any
	liveCallbacks atomic.Int64
}

// callbackState is what a listener's function holds. It is big enough to be allocated on its own, so that Go runs its
// finalizer, which is how the suite sees that the library freed the callback.
type callbackState struct {
	_        [64]byte
	actions  []any
	scenario *scenario
}

type operation func(s *scenario, on any, args []any, step map[string]any) (any, error)

// nilIfNil turns a typed nil pointer into a plain nil, so that "no object" compares equal to null.
func nilIfNil(value any) any {
	if value == nil {
		return nil
	}
	if v := reflect.ValueOf(value); v.Kind() == reflect.Pointer && v.IsNil() {
		return nil
	}
	return value
}

// resolve turns an argument of a step into a Go value.
func (s *scenario) resolve(value any) any {
	switch v := value.(type) {
	case string:
		if strings.HasPrefix(v, "$") {
			return s.vars[v]
		}
	case map[string]any:
		if name, ok := v["dict"].(string); ok {
			return makeDictionary(name, v)
		}
		if text, ok := v["repeat"].(string); ok {
			return strings.Repeat(text, int(v["times"].(float64)))
		}
	}
	return value
}

func makeDictionary(name string, fields map[string]any) any {
	flag := func(key string) bool { b, _ := fields[key].(bool); return b }
	switch name {
	case "EventInit":
		return &margen.EventInit{Bubbles: flag("bubbles"), Cancelable: flag("cancelable"), Composed: flag("composed")}
	case "AddEventListenerOptions":
		options := margen.AddEventListenerOptions{Capture: flag("capture"), Once: flag("once")}
		if passive, ok := fields["passive"].(bool); ok {
			options.Passive = &passive
		}
		return options
	}
	panic("unknown dictionary " + name)
}

func str(value any) string { return value.(string) }

func eventTarget(value any) margen.EventTargetLike { return value.(margen.EventTargetLike) }

func makeListener(s *scenario, actions []any) *margen.EventListener {
	state := &callbackState{actions: actions, scenario: s}
	s.liveCallbacks.Add(1)
	runtime.SetFinalizer(state, func(state *callbackState) { state.scenario.liveCallbacks.Add(-1) })
	return margen.NewEventListener(func(event *margen.Event) {
		s := state.scenario
		for _, raw := range state.actions {
			action := raw.(map[string]any)
			switch {
			case action["log"] != nil:
				switch action["log"] {
				case "type":
					s.log = append(s.log, event.Type())
				case "currentTargetIs":
					other := s.vars[action["var"].(string)].(margen.EventTargetLike)
					s.log = append(s.log, event.CurrentTarget().Equals(other))
				case "eventClass":
					s.log = append(s.log, reflect.TypeOf(event).Elem().Name())
				case "text":
					s.log = append(s.log, action["text"])
				}
			case action["keep"] != nil:
				s.vars[action["keep"].(string)] = event
			case action["throw"] != nil:
				panic(errors.New(action["throw"].(string)))
			case action["appendChild"] != nil:
				target := margen.NodeFrom(event.CurrentTarget())
				document := s.vars[action["document"].(string)].(*margen.Document)
				child, err := document.CreateElement(action["appendChild"].(string))
				if err != nil {
					panic(err)
				}
				if _, err := target.AppendChild(child); err != nil {
					panic(err)
				}
			}
		}
	})
}

func sameObject(a, b any) bool {
	if a == nil || b == nil {
		return false
	}
	switch left := a.(type) {
	case margen.EventTargetLike:
		right, ok := b.(margen.EventTargetLike)
		return ok && left.AsEventTarget().Equals(right)
	case margen.EventLike:
		right, ok := b.(margen.EventLike)
		return ok && left.AsEvent().Equals(right)
	}
	return false
}

func isA(value any, name string) bool {
	switch name {
	case "EventTarget":
		_, ok := value.(margen.EventTargetLike)
		return ok
	case "Node":
		_, ok := value.(margen.NodeLike)
		return ok
	case "Element":
		_, ok := value.(margen.ElementLike)
		return ok
	case "Document":
		_, ok := value.(margen.DocumentLike)
		return ok
	case "Event":
		_, ok := value.(margen.EventLike)
		return ok
	case "EventListener":
		_, ok := value.(margen.EventListenerLike)
		return ok
	case "DOMTokenList":
		_, ok := value.(margen.DOMTokenListLike)
		return ok
	}
	panic("unknown type " + name)
}

// collect makes unreachable wrappers release their engine objects: Go's finalizers queue the releases, and the
// document thread runs them.
func collect() {
	runtime.GC()
	time.Sleep(5 * time.Millisecond)
	margen.DrainReleaseQueue()
}

func unionArgument(args []any, index int) margen.AddEventListenerOptionsOrBool {
	if index >= len(args) || args[index] == nil {
		return nil
	}
	switch v := args[index].(type) {
	case bool:
		return margen.AddEventListenerOptionsOrBoolBool(v)
	case margen.AddEventListenerOptions:
		return v
	}
	panic(fmt.Sprintf("not a union member: %T", args[index]))
}

var operations map[string]operation

func init() {
	operations = map[string]operation{
		"Document.new": func(s *scenario, on any, a []any, step map[string]any) (any, error) { return margen.NewDocument() },
		"Document.createElement": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.Document).CreateElement(str(a[0]))
		},
		"Node.nodeName": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(margen.NodeLike).AsNode().NodeName(), nil
		},
		"Node.firstChild": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nilIfNil(on.(margen.NodeLike).AsNode().FirstChild()), nil
		},
		"Node.hasChildNodes": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(margen.NodeLike).AsNode().HasChildNodes()
		},
		"Node.appendChild": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(margen.NodeLike).AsNode().AppendChild(a[0].(margen.NodeLike))
		},
		"Element.tagName": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.Element).TagName(), nil
		},
		"Element.id": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.Element).Id(), nil
		},
		"Element.setId": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nil, on.(*margen.Element).SetId(str(a[0]))
		},
		"Element.getAttribute": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			value, err := on.(*margen.Element).GetAttribute(str(a[0]))
			if value == nil {
				return nil, err
			}
			return *value, err
		},
		"Element.setAttribute": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nil, on.(*margen.Element).SetAttribute(str(a[0]), str(a[1]))
		},
		"Element.classList": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.Element).ClassList(), nil
		},
		"DOMTokenList.add": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			tokens := make([]string, len(a))
			for i, token := range a {
				tokens[i] = str(token)
			}
			return nil, on.(*margen.DOMTokenList).Add(tokens...)
		},
		"DOMTokenList.value": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.DOMTokenList).Value(), nil
		},
		"DOMTokenList.length": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(on.(*margen.DOMTokenList).Length()), nil
		},
		"EventTarget.addEventListener": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			var listener margen.EventListenerLike
			if a[1] != nil {
				listener = a[1].(margen.EventListenerLike)
			}
			return nil, on.(margen.EventTargetLike).AsEventTarget().AddEventListener(str(a[0]), listener, unionArgument(a, 2))
		},
		"EventTarget.dispatchEvent": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(margen.EventTargetLike).AsEventTarget().DispatchEvent(a[0].(margen.EventLike))
		},
		"Event.new": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			var init *margen.EventInit
			if len(a) > 2 && a[2] != nil {
				init = a[2].(*margen.EventInit)
			}
			return margen.NewEvent(a[0].(margen.DocumentLike), str(a[1]), init)
		},
		"Event.type": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.Event).Type(), nil
		},
		"Event.bubbles": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return on.(*margen.Event).Bubbles(), nil
		},
		"Event.currentTarget": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nilIfNil(on.(*margen.Event).CurrentTarget()), nil
		},
		"EventListener.new": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return makeListener(s, step["args"].([]any)[0].([]any)), nil
		},
		"Node.downcast": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nilIfNil(margen.NodeFrom(eventTarget(a[0]))), nil
		},
		"Element.downcast": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nilIfNil(margen.ElementFrom(eventTarget(a[0]))), nil
		},
		"Document.downcast": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return nilIfNil(margen.DocumentFrom(eventTarget(a[0]))), nil
		},
		"sameObject": func(s *scenario, on any, a []any, step map[string]any) (any, error) { return sameObject(on, a[0]), nil },
		"isA":        func(s *scenario, on any, a []any, step map[string]any) (any, error) { return isA(on, str(a[0])), nil },
		"liveObjects": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(testdouble.LiveObjects()), nil
		},
		"liveStrings": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(testdouble.LiveStrings()), nil
		},
		"liveCallbacks": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(s.liveCallbacks.Load()), nil
		},
		"pendingReleases": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(testdouble.PendingReleases()), nil
		},
		"wrongThreadCalls": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(testdouble.WrongThreadCalls()), nil
		},
		"drainReleaseQueue": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			margen.DrainReleaseQueue()
			return nil, nil
		},
		"collect": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			collect()
			return nil, nil
		},
		"abiVersion": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return float64(margen.ABIVersion), nil
		},
		"log": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return append([]any{}, s.log...), nil
		},
		"reportedErrors": func(s *scenario, on any, a []any, step map[string]any) (any, error) {
			return append([]any{}, s.errors...), nil
		},
	}
}

// settles are the operations whose result is a count that settles after garbage collection.
var settles = map[string]bool{"liveObjects": true, "liveCallbacks": true}

func describeError(err error) (map[string]any, bool) {
	var exception *margen.DOMException
	if errors.As(err, &exception) {
		return map[string]any{"kind": "DomException", "code": float64(exception.Code), "name": exception.Name, "message": exception.Message}, true
	}
	return nil, false
}

func equalValues(actual, expected any) bool {
	return reflect.DeepEqual(actual, expected)
}

func matches(s *scenario, actual, expected any) bool {
	if m, ok := expected.(map[string]any); ok && (m["startsWith"] != nil || m["endsWith"] != nil) {
		text, isText := actual.(string)
		prefix, _ := m["startsWith"].(string)
		suffix, _ := m["endsWith"].(string)
		return isText && strings.HasPrefix(text, prefix) && strings.HasSuffix(text, suffix)
	}
	return equalValues(actual, s.resolve(expected))
}

func runStep(s *scenario, step map[string]any) error {
	op := step["op"].(string)
	switch op {
	case "release":
		delete(s.vars, step["var"].(string))
		collect()
		return nil
	case "dropOnOtherThread":
		// The finalizer of the dropped wrapper runs on a goroutine of the runtime's, not on the document thread: it
		// must queue the release. Wait until it has.
		delete(s.vars, step["var"].(string))
		deadline := time.Now().Add(5 * time.Second)
		for testdouble.PendingReleases() == 0 && time.Now().Before(deadline) {
			runtime.GC()
			time.Sleep(5 * time.Millisecond)
		}
		return nil
	}
	function := operations[op]
	var receiver any
	if name, ok := step["on"].(string); ok {
		receiver = s.vars[name]
	}
	var args []any
	if raw, ok := step["args"].([]any); ok && op != "EventListener.new" {
		for _, arg := range raw {
			args = append(args, s.resolve(arg))
		}
	}
	if expected, ok := step["throws"].(map[string]any); ok {
		_, err := function(s, receiver, args, step)
		if err == nil {
			return fmt.Errorf("%s did not fail", op)
		}
		actual, known := describeError(err)
		if !known {
			return fmt.Errorf("%s failed with %v, which is not a DOMException", op, err)
		}
		for key, want := range expected {
			if !equalValues(actual[key], want) {
				return fmt.Errorf("%s: the error's %s is %v, expected %v", op, key, actual[key], want)
			}
		}
		return nil
	}
	result, err := function(s, receiver, args, step)
	if err != nil {
		return fmt.Errorf("%s failed: %w", op, err)
	}
	if want, ok := step["is"]; ok {
		if settles[op] {
			for attempt := 0; attempt < 200 && !equalValues(result, want); attempt++ {
				collect()
				result, _ = function(s, receiver, args, step)
			}
		}
		if !matches(s, result, want) {
			return fmt.Errorf("%s: got %v, expected %v", op, result, want)
		}
	}
	if name, ok := step["as"].(string); ok {
		s.vars[name] = nilIfNil(result)
	}
	return nil
}

func settleLive(want int) int {
	live := testdouble.LiveObjects()
	for attempt := 0; attempt < 200 && live != want; attempt++ {
		collect()
		live = testdouble.LiveObjects()
	}
	return live
}

func runCase(c conformanceCase) (failure error) {
	s := &scenario{vars: map[string]any{}}
	if live := settleLive(0); live != 0 {
		return fmt.Errorf("%d objects left over from an earlier case", live)
	}
	margen.SetCallbackPanicHandler(func(value any) { s.errors = append(s.errors, fmt.Sprint(value)) })
	defer margen.SetCallbackPanicHandler(nil)
	defer func() {
		if recovered := recover(); recovered != nil {
			failure = fmt.Errorf("panic: %v", recovered)
		}
	}()
	for index, step := range c.Steps {
		if err := runStep(s, step); err != nil {
			encoded, _ := json.Marshal(step)
			return fmt.Errorf("step %d (%s): %w", index+1, encoded, err)
		}
	}
	s.vars = map[string]any{}
	if live := settleLive(0); live != 0 {
		return fmt.Errorf("%d engine objects leaked", live)
	}
	if n := testdouble.LiveStrings(); n != 0 {
		return fmt.Errorf("%d strings leaked", n)
	}
	if n := testdouble.WrongThreadCalls(); n != 0 {
		return fmt.Errorf("%d calls were made off the document thread", n)
	}
	return nil
}

func TestConformance(t *testing.T) {
	data, err := os.ReadFile(filepath.Join("..", "..", "conformance", "cases.json"))
	if err != nil {
		t.Fatal(err)
	}
	var cases suite
	if err := json.Unmarshal(data, &cases); err != nil {
		t.Fatal(err)
	}
	var lines []string
	for _, c := range cases.Cases {
		if reason, ok := c.NotApplicable[language]; ok {
			lines = append(lines, fmt.Sprintf("na %s %s", c.ID, reason))
			continue
		}
		var failure error
		onDocumentThread(t, func() { failure = runCase(c) })
		if failure != nil {
			message := strings.SplitN(failure.Error(), "\n", 2)[0]
			lines = append(lines, fmt.Sprintf("not ok %s %s", c.ID, message))
			t.Errorf("%s: %v", c.ID, failure)
			continue
		}
		lines = append(lines, "ok "+c.ID)
	}
	report := os.Getenv("MARGEN_CONFORMANCE_REPORT")
	if report == "" {
		report = filepath.Join("..", "build", "conformance.txt")
	}
	if err := os.MkdirAll(filepath.Dir(report), 0o755); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(report, []byte(strings.Join(lines, "\n")+"\n"), 0o644); err != nil {
		t.Fatal(err)
	}
}
