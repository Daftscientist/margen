package margen_test

// Per-call overhead of the Go package: what one crossing into the library costs. It is a Go benchmark, so an ordinary
// `go test` does not run it; bench/bench.sh does. It prints one line per case:
//
//	bench go <case> <nanoseconds per operation>
//
// The cases are the same in every language (bindings/bench.py explains them). The test double does almost no work, so
// the numbers are the cost of the binding itself: argument conversion, the foreign call and wrapping the result.

import (
	"fmt"
	"runtime"
	"testing"
	"time"

	"github.com/Daftscientist/margen/bindings/go/margen"
	"github.com/Daftscientist/margen/bindings/go/margen/internal/testdouble"
)

const benchTarget = 250 * time.Millisecond

// chunk is how many operations run between garbage collections' release queues being drained: wrappers are released by
// finalizers, which queue the release, and the document goroutine drains the queue.
const chunk = 20000

func timeBatch(operation func(count int), count int) time.Duration {
	started := time.Now()
	for done := 0; done < count; done += chunk {
		n := chunk
		if count-done < n {
			n = count - done
		}
		operation(n)
		margen.DrainReleaseQueue()
	}
	return time.Since(started)
}

func measure(operation func(count int)) float64 {
	count := chunk
	elapsed := timeBatch(operation, count)
	for elapsed < benchTarget/4 {
		count *= 4
		elapsed = timeBatch(operation, count)
	}
	best := float64(elapsed.Nanoseconds()) / float64(count)
	for round := 0; round < 3; round++ {
		if each := float64(timeBatch(operation, count).Nanoseconds()) / float64(count); each < best {
			best = each
		}
	}
	return best
}

func BenchmarkPerCallOverhead(b *testing.B) {
	failure := make(chan any)
	documentThread <- func() {
		defer func() { failure <- recover() }()
		runPerCallBenchmark()
	}
	if value := <-failure; value != nil {
		b.Fatalf("%v", value)
	}
}

func runPerCallBenchmark() {
	document := must(margen.NewDocument(nil))
	element := must(document.CreateElement("div", nil))
	must(document.AppendChild(element))
	target := must(document.CreateElement("span", nil))
	ok(target.AddEventListener("ping", margen.NewEventListener(func(*margen.Event) {}), nil))
	event := must(margen.NewEvent("ping", nil))

	cases := []struct {
		name      string
		operation func(count int)
	}{
		{"no-op call", func(count int) {
			for i := 0; i < count; i++ {
				testdouble.NoOp()
			}
		}},
		{"string round trip", func(count int) {
			for i := 0; i < count; i++ {
				ok(element.SetId("hello, world"))
				_ = element.Id()
			}
		}},
		{"handle retain and release", func(count int) {
			for i := 0; i < count; i++ {
				_ = document.FirstChild()
			}
		}},
		{"callback", func(count int) {
			for i := 0; i < count; i++ {
				must(target.DispatchEvent(event))
			}
		}},
	}
	runtime.GC()
	for _, c := range cases {
		fmt.Printf("bench go %s %.0f\n", c.name, measure(c.operation))
	}
}
