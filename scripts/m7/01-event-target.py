#!/usr/bin/env python3
# M7 core edit 01: EventTarget, EventListener, EventListenerMap without the JS binding layer.
# Run from the project root: python3 -I scripts/m7/01-event-target.py   (scripts/m7lib.py is the helper)
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
from m7lib import File

# ---- EventListener.h: no GC visiting, no JS function accessors.
f = File('dom/EventListener.h')
f.replace('''namespace JSC {
class AbstractSlotVisitor;
class JSObject;
class SlotVisitor;
}

''', '')
f.replace('''    virtual void visitJSFunctionInGCThread(JSC::AbstractSlotVisitor&) { }
    virtual void visitJSFunctionInGCThread(JSC::SlotVisitor&) { }

''', '')
f.replace('''    virtual JSC::JSObject* jsFunction() const { return nullptr; }
    virtual JSC::JSObject* wrapper() const { return nullptr; }

''', '')
f.replace('        JSEventListenerType,\n', '')
f.replace('        PDFJSDocumentEventListenerType,\n', '')
f.save()

# ---- EventListenerMap: listeners are never created from markup (event handler content attributes are inert).
f = File('dom/EventListenerMap.h')
f.remove_lines(r'void removeFirstEventListenerCreatedFromMarkup\(')
f.remove_lines(r'void copyEventListenersNotCreatedFromMarkupToTarget\(')
f.remove_lines(r'template<typename Visitor> void visitJSEventListenersInGCThread')
f.remove_block(r'^void EventListenerMap::visitJSEventListenersInGCThread\(')
f.save()

f = File('dom/EventListenerMap.cpp')
f.remove_block(r'^static void removeFirstListenerCreatedFromMarkup\(')
f.remove_block(r'^void EventListenerMap::removeFirstEventListenerCreatedFromMarkup\(')
f.remove_block(r'^static void copyListenersNotCreatedFromMarkupToTarget\(')
f.remove_block(r'^void EventListenerMap::copyEventListenersNotCreatedFromMarkupToTarget\(')
f.save()

# ---- EventTarget.h
f = File('dom/EventTarget.h')
f.replace('''namespace JSC {
class JSValue;
class JSObject;
}

''', '')
f.replace('class DOMWrapperWorld;\n', '')
f.replace('class JSEventListener;\n', '')
f.replace('class WebCoreOpaqueRoot;\n', '')
f.replace('    virtual WebCoreOpaqueRoot NODELETE opaqueRoot() const;\n\n', '')
f.replace('''    using AddEventListenerOptionsOrBoolean = Variant<AddEventListenerOptions, bool>;
    void addEventListenerForBindings(const AtomString& eventType, RefPtr<EventListener>&&, AddEventListenerOptionsOrBoolean&&);
    using EventListenerOptionsOrBoolean = Variant<EventListenerOptions, bool>;
    void removeEventListenerForBindings(const AtomString& eventType, RefPtr<EventListener>&&, EventListenerOptionsOrBoolean&&);
    ExceptionOr<bool> dispatchEventForBindings(Event&);

''', '')
f.replace('''    // Used for legacy "onevent" attributes.
    template<typename JSMaybeErrorEventListener>
    void setAttributeEventListener(const AtomString& eventType, JSC::JSValue listener, JSC::JSObject& jsEventTarget);
    bool setAttributeEventListener(const AtomString& eventType, RefPtr<EventListener>&&, DOMWrapperWorld&);
    RefPtr<JSEventListener> attributeEventListener(const AtomString& eventType, DOMWrapperWorld&);

''', '')
f.replace('''    template<typename Visitor>
    inline void visitJSEventListenersInGCThread(Visitor&); // Defined in EventTargetInlines.h
    void invalidateJSEventListeners(JSC::JSObject*);

''', '')
f.replace('''    bool isInGCReacheableRefMap() const { return hasEventTargetFlag(EventTargetFlag::IsInGCReachableRefMap); }
    void setIsInGCReacheableRefMap(bool flag) { setEventTargetFlag(EventTargetFlag::IsInGCReachableRefMap, flag); }

''', '')
f.save()

f = File('dom/EventTargetInlines.h')
f.replace('''template<typename Visitor>
inline void EventTarget::visitJSEventListenersInGCThread(Visitor& visitor)
{
    if (auto* data = eventTargetDataConcurrently())
        data->eventListenerMap.visitJSEventListenersInGCThread(visitor);
}

''', '')
f.save()

# ---- EventTarget.cpp
f = File('dom/EventTarget.cpp')
f.remove_block(r'^WebCoreOpaqueRoot EventTarget::opaqueRoot\(')
f.replace('''    bool listenerCreatedFromScript = [&] {
        auto* jsEventListener = dynamicDowncast<JSEventListener>(listener.get());
        return jsEventListener && !jsEventListener->wasCreatedFromMarkup();
    }();

    bool trustedOnly = false;
    if (options.webkitTrustedOnly) {
        auto* function = listener->jsFunction();
        if (function && function->realmMayBeNull() && worldForDOMObject(*function).allowAutofill())
            trustedOnly = true;
    }

    if (!ensureEventTargetData().eventListenerMap.add(eventType, listener.copyRef(), { options.capture, passive.value_or(false), options.once, trustedOnly }))
        return false;
''', '''    if (!ensureEventTargetData().eventListenerMap.add(eventType, listener.copyRef(), { options.capture, passive.value_or(false), options.once, false }))
        return false;
''')
f.replace('''        signal->addAlgorithm([weakThis = WeakPtr { *this }, eventType, listener = WeakPtr { listener }, capture = options.capture](JSC::JSValue) {''',
          '''        signal->addAlgorithm([weakThis = WeakPtr { *this }, eventType, listener = WeakPtr { listener }, capture = options.capture]() {''')
f.replace('''    if (listenerCreatedFromScript)
        InspectorInstrumentation::didAddEventListener(*this, eventType, listener.get(), options.capture);

''', '')
f.remove_block(r'^void EventTarget::addEventListenerForBindings\(')
f.remove_block(r'^void EventTarget::removeEventListenerForBindings\(')
f.replace('''    InspectorInstrumentation::willRemoveEventListener(*this, eventType, listener, options.capture);

''', '')
f.remove_block(r'^void EventTarget::setAttributeEventListener\(', with_template=True)
f.remove_lines(r'^template void EventTarget::setAttributeEventListener<')
f.remove_block(r'^bool EventTarget::setAttributeEventListener\(')
f.remove_block(r'^RefPtr<JSEventListener> EventTarget::attributeEventListener\(')
f.remove_block(r'^ExceptionOr<bool> EventTarget::dispatchEventForBindings\(')
f.replace('''    Ref context = *scriptExecutionContext();
    InspectorInstrumentation::willDispatchEvent(context, event);
''', '''    Ref context = *scriptExecutionContext();
''')
f.replace('''        if (InspectorInstrumentation::isEventListenerDisabled(*this, event.type(), callback, registeredListener->useCapture()))
            continue;

''', '')
f.replace('''        // Make sure the JS wrapper and function stay alive until the end of this scope. Otherwise,
        // event listeners with 'once' flag may get collected as soon as they get unregistered below,
        // before we call the js function.
        JSC::EnsureStillAliveScope wrapperProtector(callback->wrapper());
        JSC::EnsureStillAliveScope jsFunctionProtector(callback->jsFunction());

        if (event.isAutofillEvent()) [[unlikely]] {
            if (!callback->jsFunction()->realmMayBeNull() || !worldForDOMObject(*callback->jsFunction()).allowAutofill())
                continue; // webkitrequestautofill only fires in a world with autofill capability.
        }

''', '')
f.replace('''        InspectorInstrumentation::willHandleEvent(context, event, registeredListener);
        callback->handleEvent(context, event);
        InspectorInstrumentation::didHandleEvent(context, event, registeredListener);
''', '''        callback->handleEvent(context, event);
''')
f.replace('''
    InspectorInstrumentation::didDispatchEvent(context, event);
}''', '''}''')
f.save()
print('01 done')
