---
interface: EventTarget
engine: none
---

# EventTarget

Anything that can receive events: every node (and so every document and element), the window, and objects such as
`AbortSignal`. It keeps a list of listeners per event type and calls them when an event of that type is dispatched to
it, or passes through it on the way to a descendant.

Events in Margen are the web's: the same types, the same capture and bubble phases, the same order of listeners. They
run synchronously, from inside the call that caused them (`dispatchEvent`, `click()`, or the window's `pointer` and
`key` input), on the thread that made that call.

## constructor

Makes a plain event target that is not part of any document, to use your own objects with the event system.

Returns: a new `EventTarget` with no listeners.

```example
target = new EventTarget()
```

## addEventListener

Registers a listener for an event type. The listener is called with the event each time one of that type reaches this
target. Adding the same listener for the same type and phase twice does nothing the second time.

`options` is either a boolean, meaning `capture`, or an options dictionary: `capture` (run during the capture phase,
on the way down, instead of the bubble phase), `once` (remove the listener after its first call), `passive` (the
listener promises not to call `preventDefault`) and `signal` (an `AbortSignal` that removes the listener when it is
aborted).

Note: An error inside a listener is reported. It does not reach the caller of `dispatchEvent`.

```python
def on_click(event):
    print("clicked", event.target)

button.add_event_listener("click", on_click)
button.add_event_listener("click", on_click, {"once": True})
```

```ts
button.addEventListener("click", (event) => console.log("clicked", event.target));
button.addEventListener("click", () => console.log("only once"), { once: true });
```

```rust
button.add_event_listener("click", |event: &Event| println!("clicked {:?}", event.type_()), None)?;
```

```cpp
void listen(margen::Element& button)
{
    // Keep the listener while it is registered: removing it later needs the same object.
    static margen::EventListener on_click([](const margen::Event& event) {
        std::cout << "clicked " << event.type() << "\n";
    });
    button.add_event_listener("click", &on_click);
}
```

```c
static void on_click(void* user_data, margen_event* event)
{
    (void)user_data;
    margen_string type = margen_event_type(event);
    printf("%.*s\n", (int)type.len, type.data);
    margen_string_free(type);
}

static margen_status listen(margen_element* button)
{
    margen_event_listener* listener = margen_event_listener_new(on_click, NULL, NULL);
    margen_status status = margen_event_target_add_event_listener(margen_element_as_event_target(button), margen_str_from_cstr("click"), listener, NULL);
    /* The target keeps the listener; our reference is released either way. */
    margen_event_listener_release(listener);
    return status;
}
```

## removeEventListener

Removes a listener added with `addEventListener`. It must be the same listener, for the same type, with the same
`capture` setting; the other options do not matter. Removing a listener that was never added does nothing.

Note: Keep the listener you added, so that you can take it away later. A new one made from the same function is another
listener.

```python
button.remove_event_listener("click", on_click)
```

```ts
button.removeEventListener("click", onClick);
```

```rust
button.remove_event_listener("click", &listener, None)?;
```

```cpp
void stop_listening(margen::Element& button, const margen::EventListener& on_click)
{
    button.remove_event_listener("click", &on_click);
}
```

```c
static margen_status stop_listening(margen_element* button, margen_event_listener* listener)
{
    return margen_event_target_remove_event_listener(margen_element_as_event_target(button), margen_str_from_cstr("click"), listener, NULL);
}
```

## dispatchEvent

Sends an event to this target. It travels down from the window through each ancestor (capture), reaches the target,
then travels back up (bubble) if the event `bubbles`. Each listener on the path runs in turn. The call returns when
every listener has run. A listener stops what a cancelable event would do with `preventDefault`.

Returns: false if a listener stopped what the event would do, true otherwise.

Errors: `InvalidStateError` if the event is already being dispatched, or was never initialised.

```example
event = new Event("refresh")
handled = element.dispatchEvent(event)
```
