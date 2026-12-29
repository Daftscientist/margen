---
interface: Event
engine: none
---

# Event

Something that happened, delivered to listeners: a click, a key press, a change of focus, or an event you make and
dispatch yourself. Every event has a `type` (its name, such as `"click"`), a `target` (where it was dispatched) and
flags that say whether it bubbles and whether it can be cancelled. More specific events (`MouseEvent`, `KeyboardEvent`,
`CustomEvent` and others) inherit from it.

An event travels in three phases: capture (from the window down to the target's parent), at the target, and bubble
(back up, if it bubbles). `eventPhase` and `currentTarget` tell a listener where the event is now.

```example
event = new Event("refresh")
type = event.type
```

## constructor

Makes an event of a type, ready to dispatch. The optional `EventInit` sets `bubbles`, `cancelable` and `composed`, all
false by default. An event you make has `isTrusted` false.

Returns: a new event, not yet dispatched.

```example
event = new Event("refresh")
```

## type

The event's name, such as `"click"` or `"input"`. Listeners are matched by it.

Returns: the name.

```example
type = event.type
```

## target

The object the event was dispatched to. For a click, the innermost element under the pointer.

Returns: the target, or null before the event is dispatched.

```example
target = event.target
```

## currentTarget

The object whose listener is running now: the target itself, or one of its ancestors while the event captures or
bubbles. Outside a listener it is null.

Returns: the current target, or null.

```example
current = event.currentTarget
```

## composedPath

The objects the event goes through: the target first, then the elements around it, up to the document. Ask for it in a
listener.

Returns: a list of targets. It is empty when the event is not being dispatched.

```example
path = event.composedPath()
```

## eventPhase

Which phase the event is in: one of the constants `NONE` (0, not being dispatched), `CAPTURING_PHASE` (1), `AT_TARGET`
(2) and `BUBBLING_PHASE` (3).

Returns: the phase number.

```example
phase = event.eventPhase
```

## cancelBubble

An old way to stop propagation: setting it to true does what `stopPropagation` does. Reading it tells whether
propagation has been stopped.

Returns: true if propagation was stopped.

```example
event.cancelBubble = true
```

## bubbles

Whether the event travels back up through the target's ancestors after reaching it.

Returns: true for bubbling events.

```example
bubbles = event.bubbles
```

## cancelable

Whether `preventDefault` has any effect on this event.

Returns: true if the event can be cancelled.

```example
cancelable = event.cancelable
```

## defaultPrevented

Whether a listener has cancelled the event with `preventDefault` (only possible when it is `cancelable`).

Returns: true if the event was cancelled.

```example
prevented = event.defaultPrevented
```

## composed

Whether the event crosses shadow-root boundaries on its way up, reaching listeners outside the shadow tree it started
in.

Returns: true for composed events.

```example
composed = event.composed
```

## isTrusted

Whether the engine made the event, rather than your code with the constructor and `dispatchEvent`.

Returns: true for events the engine dispatched itself.

```example
trusted = event.isTrusted
```

## timeStamp

When the event was made, in milliseconds on the window's clock. Nothing moves that clock yet, so it is 0.

Returns: the time in milliseconds.

```example
time = event.timeStamp
```

## srcElement

An old name for `target`. Prefer `target`.

Returns: the same object as `target`.

```example
target = event.srcElement
```

## returnValue

An old way to cancel an event: setting it to false does what `preventDefault` does. Reading it gives false once the
event has been cancelled. Prefer `preventDefault` and `defaultPrevented`.

Returns: false if the event was cancelled, true otherwise.

```example
event.returnValue = false
```

## stopPropagation

Stops the event from reaching any further objects on its path. Listeners on the current object still run.

```example
event.stopPropagation()
```

## stopImmediatePropagation

Stops the event at once: no further object on the path receives it, and no further listener on the current object
runs.

```example
event.stopImmediatePropagation()
```

## preventDefault

Cancels the event, if it is `cancelable`: the action the engine would take next (following a link, checking a box,
submitting a form) does not happen, and `dispatchEvent` returns false. On an event that is not cancelable, or from a
passive listener, it does nothing.

```example
event.preventDefault()
```

## initEvent

The old way to set up an event made with `document.createEvent`: sets its type and its `bubbles` and `cancelable`
flags. It does nothing while the event is being dispatched. Prefer the constructor.

```example
event.initEvent("refresh", true, false)
```

## NONE

The value of `eventPhase` (0) when the event is not being dispatched.

## CAPTURING_PHASE

The value of `eventPhase` (1) while the event travels down through the target's ancestors.

## AT_TARGET

The value of `eventPhase` (2) while listeners on the target itself run.

## BUBBLING_PHASE

The value of `eventPhase` (3) while the event travels back up through the target's ancestors.
