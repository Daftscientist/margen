// Tests of the C# package against the C test double (bindings/testdouble). Run them with test/run.sh from bindings/csharp.

using System;
using System.Collections.Generic;
using System.Threading;
using Xunit;

namespace Margen.Tests;

public class HandleTests : EngineTest
{
    [Fact]
    public void AbiVersionMatches() => Assert.Equal(1, Library.AbiVersion);

    [Fact]
    public void CreateAndNavigate() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var div = document.CreateElement("div");
        Assert.Equal("DIV", div.TagName);
        Assert.Null(div.FirstChild);
        var same = document.AppendChild(div);
        Assert.Equal(div, same);
        Assert.NotSame(div, same);
        Assert.True(document.HasChildNodes());
        Assert.Equal(div, document.FirstChild);
    });

    [Fact]
    public void ObjectsAreReleasedWhenCollected()
    {
        OnDocumentThread(() =>
        {
            var document = TestWindows.NewDocument();
            document.CreateElement("div");
            Assert.Equal(2, TestDouble.margen_testing_live_objects());
        });
        Settle(0, "the wrappers are unreachable now");
    }

    [Fact]
    public void DisposeReleasesAtOnce() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var div = document.CreateElement("div");
        div.Dispose();
        Assert.Equal(1, TestDouble.margen_testing_live_objects());
        Assert.Throws<ObjectDisposedException>(() => div.TagName);
        document.Dispose();
        Assert.Equal(0, TestDouble.margen_testing_live_objects());
    });

    [Fact]
    public void TheTreeKeepsChildrenAlive()
    {
        Node? child = null;
        OnDocumentThread(() =>
        {
            var document = TestWindows.NewDocument();
            document.AppendChild(document.CreateElement("p"));
            child = document.FirstChild;
        });
        Settle(1, "the wrapper alone keeps the detached element alive: the document owned it, nothing else did");
        OnDocumentThread(() => Assert.Equal("P", child!.NodeName));
        child = null;
    }

    [Fact]
    public void Downcast() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var element = document.CreateElement("span");
        var asNode = document.AppendChild(element);
        Assert.IsType<Node>(asNode);
        var again = Element.Downcast(asNode);
        Assert.NotNull(again);
        Assert.Equal("SPAN", again!.TagName);
        Assert.Null(Element.Downcast(document));
        Assert.NotNull(Document.Downcast(document));
    });

    [Fact]
    public void AnElementIsANodeAndAnEventTarget() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var element = document.CreateElement("div");
        Assert.IsAssignableFrom<Node>(element);
        Assert.IsAssignableFrom<EventTarget>(element);
        Assert.Equal("DIV", element.NodeName);   // a Node member, through an Element
        document.AppendChild(element);
    });

    [Fact]
    public void ANullArgumentIsRejected() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        Assert.Throws<ArgumentNullException>(() => document.AppendChild(null!));
    });
}

public class StringTests : EngineTest
{
    [Fact]
    public void AttributesRoundTripUtf8() => OnDocumentThread(() =>
    {
        var div = TestWindows.NewDocument().CreateElement("div");
        const string text = "héllo 世界 \U0001F600";
        div.Id = text;
        Assert.Equal(text, div.Id);
        div.SetAttribute("data-x", "");
        Assert.Equal("", div.GetAttribute("data-x"));
    });

    [Fact]
    public void NullString() => OnDocumentThread(() =>
        Assert.Null(TestWindows.NewDocument().CreateElement("div").GetAttribute("missing")));

    [Fact]
    public void AttributeNamesAreCaseInsensitive() => OnDocumentThread(() =>
    {
        var div = TestWindows.NewDocument().CreateElement("div");
        div.SetAttribute("Title", "t");
        Assert.Equal("t", div.GetAttribute("TITLE"));
    });

    [Fact]
    public void StringsArePassedWithTheirLength() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        document.CreateElement("a");
        // The test double checks every byte of a name. If the binding stopped at the NUL ("a") this would succeed.
        Assert.Throws<InvalidCharacterError>(() => document.CreateElement("a\0b"));
    });

    [Fact]
    public void ALoneSurrogateDoesNotFail() => OnDocumentThread(() =>
    {
        var div = TestWindows.NewDocument().CreateElement("div");
        div.Id = "a\ud800b";
        Assert.Equal("a�b", div.Id);   // it becomes U+FFFD, as Encoding.UTF8 does
    });

    [Fact]
    public void SequencesOfStrings() => OnDocumentThread(() =>
    {
        var div = TestWindows.NewDocument().CreateElement("div");
        var classes = div.ClassList;
        classes.Add("a", "b", "a");
        Assert.Equal("a b", classes.Value);
        Assert.Equal(2u, classes.Length);
        classes.Add();
        Assert.Equal("a b", div.GetAttribute("class"));   // the list is a live view of the attribute
    });
}

public class ErrorTests : EngineTest
{
    [Fact]
    public void InvalidCharacter() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var error = Assert.Throws<InvalidCharacterError>(() => document.CreateElement("not a name"));
        Assert.IsAssignableFrom<DomException>(error);
        Assert.Equal(5, error.Code);
        Assert.Equal("InvalidCharacterError", error.Name);
        Assert.Equal("The string contains invalid characters.", error.DomMessage);
        Assert.Equal("InvalidCharacterError: The string contains invalid characters.", error.Message);
    });

    [Fact]
    public void HierarchyRequest() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var parent = document.CreateElement("div");
        var child = document.CreateElement("div");
        parent.AppendChild(child);
        Assert.Throws<HierarchyRequestError>(() => child.AppendChild(parent));
    });

    [Fact]
    public void SyntaxErrorKeepsItsWebName() => OnDocumentThread(() =>
    {
        var div = TestWindows.NewDocument().CreateElement("div");
        var error = Assert.Throws<SyntaxError>(() => div.ClassList.Add(""));
        Assert.Equal(12, error.Code);
        Assert.Equal("SyntaxError", error.Name);
    });

    [Fact]
    public void AFailedCallChangesNothing() => OnDocumentThread(() =>
    {
        var classes = TestWindows.NewDocument().CreateElement("div").ClassList;
        classes.Add("ok");
        Assert.Throws<InvalidCharacterError>(() => classes.Add("fine", "has space"));
        Assert.Equal("ok", classes.Value);
    });
}

public class DictionaryAndUnionTests : EngineTest
{
    [Fact]
    public void EventInitDictionary() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        Assert.False(new Event("click").Bubbles);   // no dictionary: the defaults
        Assert.True(new Event("click", new EventInit { Bubbles = true }).Bubbles);
        Assert.False(new Event("click", new EventInit()).Bubbles);
    });

    [Fact]
    public void AUnionTakesADictionaryABooleanOrNothing() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var div = document.CreateElement("div");
        var calls = new List<string>();
        var listener = new EventListener(e => calls.Add(e.Type));
        div.AddEventListener("a", listener, new AddEventListenerOptions { Once = true });
        div.AddEventListener("b", listener, true);
        div.AddEventListener("c", listener, null);
        div.AddEventListener("d", listener);
        div.AddEventListener("e", null);
        foreach (var name in new[] { "a", "a", "b" })
            div.DispatchEvent(new Event(name));
        Assert.Equal(new[] { "a", "b" }, calls);   // 'a' was once; 'b' ran once
    });
}

public class CallbackTests : EngineTest
{
    [Fact]
    public void TheListenerReceivesTheEvent() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var div = document.CreateElement("div");
        var seen = new List<string>();
        // The delegate must not hold div: the engine keeps it alive as long as div lives, so the pair would never be
        // freed (docs/BINDINGS.md, section 2). It gets the target from the event instead.
        div.AddEventListener("click", new EventListener(e => seen.Add(e.Type + " " + (e.CurrentTarget is not null))));
        Assert.True(div.DispatchEvent(new Event("click")));
        Assert.Equal(new[] { "click True" }, seen);
    });

    [Fact]
    public void AnEventMayBeKeptAfterTheCallback()
    {
        Event? kept = null;
        OnDocumentThread(() =>
        {
            var document = TestWindows.NewDocument();
            var div = document.CreateElement("div");
            div.AddEventListener("x", new EventListener(e => kept = e));
            div.DispatchEvent(new Event("x"));
            Assert.Equal("x", kept!.Type);   // the wrapper holds a reference of its own
        });
        kept = null;
    }

    [Fact]
    public void AnExceptionInAListenerIsReportedAndDispatchGoesOn()
    {
        var reported = new List<Exception>();
        var previous = Library.CallbackExceptionHandler;
        Library.CallbackExceptionHandler = reported.Add;
        try
        {
            OnDocumentThread(() =>
            {
                var document = TestWindows.NewDocument();
                var div = document.CreateElement("div");
                var order = new List<string>();
                div.AddEventListener("x", new EventListener(_ =>
                {
                    order.Add("bad");
                    throw new InvalidOperationException("boom");
                }));
                div.AddEventListener("x", new EventListener(_ => order.Add("good")));
                div.DispatchEvent(new Event("x"));
                Assert.Equal(new[] { "bad", "good" }, order);
            });
        }
        finally
        {
            Library.CallbackExceptionHandler = previous;
        }
        Assert.Equal("boom", Assert.Single(reported).Message);
    }

    [Fact]
    public void AListenerMayChangeTheTree() => OnDocumentThread(() =>
    {
        var document = TestWindows.NewDocument();
        var div = document.CreateElement("div");
        div.AddEventListener("x", new EventListener(e =>
            Node.Downcast(e.CurrentTarget!)!.AppendChild(document.CreateElement("i"))));
        div.DispatchEvent(new Event("x"));
        Assert.True(div.HasChildNodes());
    });

    [Fact]
    public void TheDelegateIsFreedWithTheListener()
    {
        WeakReference weak = null!;
        OnDocumentThread(() =>
        {
            var document = TestWindows.NewDocument();
            var div = document.CreateElement("div");
            var marker = new object();
            weak = new WeakReference(marker);
            div.AddEventListener("x", new EventListener(_ => GC.KeepAlive(marker)));
        });
        // Dropping the target dropped the listener; the engine then freed the user data, and with it the delegate.
        Settle(0, "the target and its listener are unreachable now");
        for (var attempt = 0; attempt < 100 && weak.IsAlive; attempt++)
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();
            Thread.Sleep(5);
        }
        Assert.False(weak.IsAlive, "the delegate was released with the listener");
    }
}

public class FinalizerTests : EngineTest
{
    [Fact]
    public void AFinalizerReleasesAtOnceNotThroughTheQueue()
    {
        OnDocumentThread(() =>
        {
            var document = TestWindows.NewDocument();
            document.CreateElement("div");
        });
        // The finalizer thread is not the engine's thread: the library hands the release over, so nothing waits in the
        // queue and nothing needs draining.
        GC.Collect();
        GC.WaitForPendingFinalizers();
        Assert.Equal(0, TestDouble.margen_testing_pending_releases());
        Assert.Equal(0, TestDouble.margen_testing_live_objects());
    }
}
