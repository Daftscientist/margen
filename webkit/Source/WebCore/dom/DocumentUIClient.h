// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/InputMode.h>

namespace WebCore {


class Color; class Event; class HTMLElement; class ValidatedFormListedElement; class IntSize; struct ViewportArguments; enum class DisabledAdaptations : uint8_t; enum class BroadcastFocusedElement : bool;
class ColorChooser; class ColorChooserClient; class DataListSuggestionPicker; class DataListSuggestionsClient;
class DateTimeChooser; class DateTimeChooserClient; class Element; class FileChooser; class FileIconLoader;
class HTMLInputElement; class HTMLSelectElement; class HTMLTextFormControlElement; class PopupMenu; class PopupMenuClient;
class PopupOpeningObserver; class SearchPopupMenu; struct FocusOptions;

class DocumentUIClient {
public:
    virtual ~DocumentUIClient() = default;
    virtual bool hasValidationMessageClient() const = 0;
    virtual void animationDidFinishForElement(Element&) = 0;
    // form-control UI
    virtual RefPtr<PopupMenu> createPopupMenu(PopupMenuClient&) const = 0;
    virtual RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const = 0;
    virtual RefPtr<DataListSuggestionPicker> createDataListSuggestionPicker(DataListSuggestionsClient&) = 0;
    virtual RefPtr<ColorChooser> createColorChooser(ColorChooserClient&, const Color& initialColor) = 0;
    virtual RefPtr<DateTimeChooser> createDateTimeChooser(DateTimeChooserClient&) = 0;
    virtual void runOpenPanel(FileChooser&) = 0;
    virtual void loadIconForFiles(const Vector<String>&, FileIconLoader&) = 0;
    virtual void registerPopupOpeningObserver(PopupOpeningObserver&) = 0;
    virtual void unregisterPopupOpeningObserver(PopupOpeningObserver&) = 0;
    virtual bool canShowDataListSuggestionLabels() const = 0;
    virtual void handleAutoFillButtonClick(HTMLInputElement&) = 0;
    // Captures the current Page strongly across the autofill request event.
    virtual Function<void(HTMLInputElement&)> autoFillButtonClickCallback() = 0;
    virtual void didProgrammaticallyClearTextFormControl(const HTMLTextFormControlElement&) = 0;
    virtual void inputElementDidResignStrongPasswordAppearance(HTMLInputElement&) = 0;
    virtual void performSwitchHapticFeedback() = 0;
    virtual bool showDataDetectorsUIForElement(const Element&, const Event&) = 0;
    // validation bubbles (ValidationMessageClient)
    virtual void showValidationMessage(const Element& anchor, const String& message) = 0;
    virtual void hideValidationMessage(const Element& anchor) = 0;
    virtual bool isValidationMessageVisible(const Element& anchor) const = 0;
    virtual void scheduleValidationMessageUpdate(ValidatedFormListedElement&, HTMLElement& anchor) = 0;
    // focus and form notifications
    virtual void focusedElementChanged(Element*, const FocusOptions&, BroadcastFocusedElement) = 0;
    virtual void elementDidFocus(Element&, const FocusOptions&) = 0;
    virtual void elementDidRefocus(Element&, const FocusOptions&) = 0;
    virtual void elementDidBlur(Element&) = 0;
    virtual void focusedSelectElementDidChangeOptions(const HTMLSelectElement&) = 0;
    virtual void focusedElementDidChangeReadOnly(Element&) = 0;
    virtual void focusedElementDidChangeInputMode(Element&, InputMode) = 0;
    virtual bool shouldNotifyOnFormChanges() = 0;
    virtual void didAssociateFormControls(const Vector<Ref<Element>>&) = 0;
    // document-level notifications
    virtual void didReceiveDocType() = 0;
    virtual void dispatchViewportPropertiesDidChange(const ViewportArguments&) const = 0;
    virtual void dispatchDisabledAdaptationsDidChange(const OptionSet<DisabledAdaptations>&) const = 0;
    virtual void themeColorChanged() const = 0;
    virtual void wheelEventHandlersChanged(bool hasHandlers) = 0;
    virtual void didInvalidateDocumentMarkerRects() = 0;
    virtual void imageOrMediaDocumentSizeChanged(const IntSize&) = 0;
};

} // namespace WebCore
