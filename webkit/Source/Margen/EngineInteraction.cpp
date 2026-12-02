// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// The interaction operations of Margen::Page (full profile): pointer, wheel and keyboard input, input method,
// focus, selection and clipboard commands, and pickers. Split out of Engine.cpp unchanged.

#include "config.h"

#include "EngineImpl.h"

#if MARGEN_INTERACTION
#include <WebCore/Color.h>
#include <WebCore/Document.h>
#include <WebCore/DocumentInlines.h>
#include <WebCore/Editor.h>
#include <WebCore/ElementInlines.h>
#include <WebCore/EventHandler.h>
#include <WebCore/FocusController.h>
#include <WebCore/HTMLInputElement.h>
#include <WebCore/HTMLSelectElement.h>
#include <WebCore/HandleUserInputEventResult.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/MouseEventTypes.h>
#include <WebCore/NodeInlines.h>
#include <WebCore/PlatformKeyboardEvent.h>
#include <WebCore/PlatformMouseEvent.h>
#include <WebCore/PlatformWheelEvent.h>
#include <WebCore/ScrollingCoordinatorTypes.h>
#include <WebCore/UserGestureIndicator.h>
#include <cstdio>
#include <wtf/MonotonicTime.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

uint32_t Page::Impl::openPicker(PickerSpec&& spec, PendingPicker&& pending)
{
    uint32_t pickerId = nextPickerId++;
    pickers[pickerId] = std::move(pending);
    deferred.push_back([this, pickerId, spec = std::move(spec)] {
        if (!pickers.count(pickerId))
            return; // the element went away before the host heard of it
        const HostClient& client = engine.client;
        if (!client.onPicker) {
            auto entry = std::move(pickers[pickerId]);
            pickers.erase(pickerId);
            if (entry.cancel)
                entry.cancel();
            return;
        }
        std::vector<const char*> labels;
        for (auto& label : spec.labels)
            labels.push_back(label.c_str());
        PickerRequest request;
        request.page = id;
        request.id = pickerId;
        request.kind = spec.kind;
        request.x = spec.x;
        request.y = spec.y;
        request.width = spec.width;
        request.height = spec.height;
        request.multiple = spec.multiple;
        request.accept = spec.accept.c_str();
        request.color = spec.color.c_str();
        request.supportsAlpha = spec.supportsAlpha;
        request.inputType = spec.inputType.c_str();
        request.value = spec.value.c_str();
        request.minimum = spec.minimum;
        request.maximum = spec.maximum;
        request.step = spec.step;
        request.optionCount = static_cast<int>(labels.size());
        request.optionLabels = labels.empty() ? nullptr : labels.data();
        request.optionFlags = spec.flags.empty() ? nullptr : spec.flags.data();
        request.selectedIndex = spec.selectedIndex;
        client.onPicker(client.userData, &request);
    });
    return pickerId;
}

bool Page::mouseEvent(MouseAction action, double x, double y, MouseButton button, unsigned modifiers, int clickCount)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();

    OptionSet<PlatformEvent::Modifier> platformModifiers;
    if (modifiers & ModShift)
        platformModifiers.add(PlatformEvent::Modifier::ShiftKey);
    if (modifiers & ModCtrl)
        platformModifiers.add(PlatformEvent::Modifier::ControlKey);
    if (modifiers & ModAlt)
        platformModifiers.add(PlatformEvent::Modifier::AltKey);
    if (modifiers & ModMeta)
        platformModifiers.add(PlatformEvent::Modifier::MetaKey);

    WebCore::MouseButton platformButton = WebCore::MouseButton::None;
    switch (button) {
    case MouseButton::Left:
        platformButton = WebCore::MouseButton::Left;
        break;
    case MouseButton::Middle:
        platformButton = WebCore::MouseButton::Middle;
        break;
    case MouseButton::Right:
        platformButton = WebCore::MouseButton::Right;
        break;
    case MouseButton::None:
        break;
    }

    PlatformEvent::Type type = action == MouseAction::Down ? PlatformEvent::Type::MousePressed
        : action == MouseAction::Up ? PlatformEvent::Type::MouseReleased
        : PlatformEvent::Type::MouseMoved;
    if (action == MouseAction::Move)
        clickCount = 0;
    PlatformMouseEvent event(DoublePoint(x, y), DoublePoint(x, y), platformButton, type, clickCount, platformModifiers,
        MonotonicTime::now(), 0, SyntheticClickType::NoTap, MouseEventInputSource::UserDriven);

    switch (action) {
    case MouseAction::Down:
        return frame->eventHandler().handleMousePressEvent(event).wasHandled();
    case MouseAction::Up:
        return frame->eventHandler().handleMouseReleaseEvent(event).wasHandled();
    case MouseAction::Move:
        return frame->eventHandler().mouseMoved(event).wasHandled();
    }
    return false;
}

namespace {

OptionSet<PlatformEvent::Modifier> toPlatformModifiers(unsigned modifiers)
{
    OptionSet<PlatformEvent::Modifier> result;
    if (modifiers & ModShift)
        result.add(PlatformEvent::Modifier::ShiftKey);
    if (modifiers & ModCtrl)
        result.add(PlatformEvent::Modifier::ControlKey);
    if (modifiers & ModAlt)
        result.add(PlatformEvent::Modifier::AltKey);
    if (modifiers & ModMeta)
        result.add(PlatformEvent::Modifier::MetaKey);
    return result;
}

struct KeyInfo {
    int virtualKeyCode { 0 };
    String keyIdentifier;
    String code;
    String defaultText;
};

// Maps a DOM key value to what WebCore's keyboard events carry (Windows virtual key codes, legacy key
// identifiers, DOM codes). Keys that are not listed still type their text; they just have no key code.
KeyInfo keyInfoFor(const std::string& key)
{
    struct Entry {
        const char* key;
        int vk;
        const char* identifier;
        const char* code;
        const char* text;
    };
    static const Entry named[] = {
        { "Enter", 13, "Enter", "Enter", "\r" },
        { "Backspace", 8, "U+0008", "Backspace", "\b" },
        { "Tab", 9, "U+0009", "Tab", "\t" },
        { "Escape", 27, "U+001B", "Escape", "\x1B" },
        { "Delete", 46, "U+007F", "Delete", "\x7F" },
        { "ArrowLeft", 37, "Left", "ArrowLeft", "" },
        { "ArrowUp", 38, "Up", "ArrowUp", "" },
        { "ArrowRight", 39, "Right", "ArrowRight", "" },
        { "ArrowDown", 40, "Down", "ArrowDown", "" },
        { "Home", 36, "Home", "Home", "" },
        { "End", 35, "End", "End", "" },
        { "PageUp", 33, "PageUp", "PageUp", "" },
        { "PageDown", 34, "PageDown", "PageDown", "" },
        { " ", 32, "U+0020", "Space", " " },
    };
    for (auto& entry : named) {
        if (key == entry.key)
            return { entry.vk, String::fromLatin1(entry.identifier), String::fromLatin1(entry.code), String::fromLatin1(entry.text) };
    }
    if (key.size() == 1) {
        char c = key[0];
        char buffer[16];
        if (c >= 'a' && c <= 'z') {
            char upper = static_cast<char>(c - 'a' + 'A');
            snprintf(buffer, sizeof buffer, "U+%04X", upper);
            return { upper, String::fromLatin1(buffer), String::fromLatin1((std::string("Key") + upper).c_str()), String::fromLatin1(std::string(1, c).c_str()) };
        }
        if (c >= 'A' && c <= 'Z') {
            snprintf(buffer, sizeof buffer, "U+%04X", c);
            return { c, String::fromLatin1(buffer), String::fromLatin1((std::string("Key") + c).c_str()), String::fromLatin1(std::string(1, c).c_str()) };
        }
        if (c >= '0' && c <= '9') {
            snprintf(buffer, sizeof buffer, "U+%04X", c);
            return { c, String::fromLatin1(buffer), String::fromLatin1((std::string("Digit") + c).c_str()), String::fromLatin1(std::string(1, c).c_str()) };
        }
    }
    return { };
}

} // namespace

bool Page::wheelEvent(double x, double y, double deltaX, double deltaY, unsigned modifiers)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();
    auto platformModifiers = toPlatformModifiers(modifiers);
    // WebCore's wheel deltas point the way the content moves; the DOM's point the way the user scrolls.
    constexpr float pixelsPerTick = 40;
    PlatformWheelEvent event(IntPoint(static_cast<int>(x), static_cast<int>(y)), IntPoint(static_cast<int>(x), static_cast<int>(y)),
        static_cast<float>(-deltaX), static_cast<float>(-deltaY), static_cast<float>(-deltaX) / pixelsPerTick, static_cast<float>(-deltaY) / pixelsPerTick,
        PlatformWheelEventGranularity::ScrollByPixelWheelEvent,
        platformModifiers.contains(PlatformEvent::Modifier::ShiftKey), platformModifiers.contains(PlatformEvent::Modifier::ControlKey),
        platformModifiers.contains(PlatformEvent::Modifier::AltKey), platformModifiers.contains(PlatformEvent::Modifier::MetaKey));
    auto result = frame->eventHandler().handleWheelEvent(event, { WheelEventProcessingSteps::SynchronousScrolling, WheelEventProcessingSteps::BlockingDOMEventDispatch });
    m_impl->settleAndLayout();
    return result.first.wasHandled();
}

bool Page::keyEvent(KeyAction action, const std::string& key, const std::string& text, unsigned modifiers)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    m_impl->settleAndLayout();
    KeyInfo info = keyInfoFor(key);
    String typed = text.empty() ? info.defaultText : String::fromUTF8(text.c_str());
    if (key == "Enter" && !text.empty())
        typed = "\r"_s; // WebCore expects a carriage return for Enter
    // A key that is itself a single character types that character (punctuation, symbols).
    if (typed.isEmpty() && !info.virtualKeyCode && text.empty()) {
        String keyAsText = String::fromUTF8(key.c_str());
        if (keyAsText.length() == 1 && keyAsText[0] >= 0x20)
            typed = keyAsText;
    }
    auto platformModifiers = toPlatformModifiers(modifiers);
    // Shortcuts (Ctrl or Meta held) produce no text.
    if (platformModifiers.contains(PlatformEvent::Modifier::ControlKey) || platformModifiers.contains(PlatformEvent::Modifier::MetaKey))
        typed = emptyString();
    String keyName = String::fromUTF8(key.c_str());
    PlatformKeyboardEvent event(action == KeyAction::Down ? PlatformEvent::Type::KeyDown : PlatformEvent::Type::KeyUp,
        action == KeyAction::Down ? typed : emptyString(), action == KeyAction::Down ? typed : emptyString(), keyName, info.code, info.keyIdentifier,
        info.virtualKeyCode, false, false, false, platformModifiers, MonotonicTime::now());
    bool handled = frame->eventHandler().keyEvent(event);
    m_impl->settleAndLayout();
    return handled;
}

bool Page::insertText(const std::string& text)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    bool handled = frame->editor().insertText(String::fromUTF8(text.c_str()), nullptr);
    m_impl->settleAndLayout();
    return handled;
}

bool Page::setComposition(const std::string& text, unsigned cursor)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    String composition = String::fromUTF8(text.c_str());
    Vector<CompositionUnderline> underlines;
    underlines.append(CompositionUnderline(0, composition.length(), CompositionUnderlineColor::TextColor, Color::black, false));
    frame->editor().setComposition(composition, underlines, { }, { }, cursor, cursor);
    m_impl->settleAndLayout();
    return true;
}

bool Page::commitComposition(const std::string& text)
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    frame->editor().confirmComposition(String::fromUTF8(text.c_str()));
    m_impl->settleAndLayout();
    return true;
}

bool Page::cancelComposition()
{
    HostCallbackScope scope(*m_impl);
    RefPtr frame = m_impl->frame();
    if (!frame)
        return false;
    // WebCore's own cancelComposition only abandons the composition state and leaves the text in place (the
    // platform is expected to have removed it). The host's cancel means "discard what I was composing", so
    // replace the uncommitted text with nothing.
    if (!frame->editor().hasComposition())
        return false;
    frame->editor().confirmComposition(emptyString());
    m_impl->settleAndLayout();
    return true;
}

void Page::setFocused(bool focused)
{
    HostCallbackScope scope(*m_impl);
    if (!m_impl->page)
        return;
    m_impl->page->focusController().setActive(focused);
    m_impl->page->focusController().setFocused(focused);
    // WebCore matches :focus lazily against the page's focus state and does not restyle when only that
    // state changes, so restyle the focused element and its ancestors ourselves.
    if (RefPtr frame = m_impl->frame(); frame && frame->document()) {
        for (RefPtr element = frame->document()->focusedElement(); element; element = element->parentElementInComposedTree())
            element->invalidateStyle();
    }
    m_impl->settleAndLayout();
}

bool Page::focusElement(const std::string& elementId)
{
    HostCallbackScope scope(*m_impl);
    RefPtr element = m_impl->elementById(elementId);
    if (!element)
        return false;
    element->focus();
    m_impl->settleAndLayout();
    return true;
}

std::string Page::focusedElementId()
{
    RefPtr frame = m_impl->frame();
    if (!frame || !frame->document())
        return { };
    RefPtr focused = frame->document()->focusedElement();
    if (!focused)
        return { };
    CString utf8 = focused->getIdAttribute().string().utf8();
    return std::string(utf8.data(), utf8.length());
}

std::string Page::selectedText()
{
    RefPtr frame = m_impl->frame();
    if (!frame)
        return { };
    CString utf8 = frame->editor().selectedText().utf8();
    return std::string(utf8.data(), utf8.length());
}

namespace {
bool runEditorCommand(Page::Impl& impl, const char* name)
{
    HostCallbackScope scope(impl);
    RefPtr frame = impl.frame();
    if (!frame)
        return false;
    bool done = frame->editor().command(String::fromLatin1(name)).execute();
    impl.settleAndLayout();
    return done;
}
} // namespace

bool Page::selectAll() { return runEditorCommand(*m_impl, "SelectAll"); }
bool Page::copy() { return runEditorCommand(*m_impl, "Copy"); }
bool Page::cut() { return runEditorCommand(*m_impl, "Cut"); }
bool Page::paste() { return runEditorCommand(*m_impl, "Paste"); }

bool Page::completePicker(uint32_t id, const PickerResult& result)
{
    HostCallbackScope scope(*m_impl);
    auto it = m_impl->pickers.find(id);
    if (it == m_impl->pickers.end())
        return false;
    auto pending = std::move(it->second);
    m_impl->pickers.erase(it);
    if (pending.complete)
        pending.complete(result);
    m_impl->settleAndLayout();
    return true;
}

bool Page::cancelPicker(uint32_t id)
{
    HostCallbackScope scope(*m_impl);
    auto it = m_impl->pickers.find(id);
    if (it == m_impl->pickers.end())
        return false;
    auto pending = std::move(it->second);
    m_impl->pickers.erase(it);
    if (pending.cancel)
        pending.cancel();
    m_impl->settleAndLayout();
    return true;
}

bool Page::showPicker(const std::string& elementId)
{
    HostCallbackScope scope(*m_impl);
    RefPtr element = m_impl->elementById(elementId);
    if (!element)
        return false;
    m_impl->settleAndLayout();
    // The host's trigger counts as the user's activation.
    UserGestureIndicator gesture(IsProcessingUserGesture::Yes, &element->document());
    if (RefPtr input = dynamicDowncast<HTMLInputElement>(*element))
        return !input->showPicker().hasException();
    if (RefPtr select = dynamicDowncast<HTMLSelectElement>(*element))
        return !select->showPicker().hasException();
    return false;
}

} // namespace Margen

#endif // MARGEN_INTERACTION
