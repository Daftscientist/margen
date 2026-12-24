// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

class EventListener {
public:
    static EventListener create(Function function);
};

class Element {
public:
    // Element.DOMString? getAttribute(DOMString qualifiedName)
    std::optional<std::string> get_attribute(std::string_view qualified_name) const;
    // Element.attribute DOMString id; (getter)
    std::string id() const;
    // Element.attribute DOMString id; (setter)
    void set_id(std::string_view value) const;
    // Element.attribute DOMTokenList classList; (getter)
    DOMTokenList class_list() const;
};

class DOMTokenList {
public:
    // DOMTokenList.undefined add(DOMString... tokens)
    void add(std::initializer_list<std::string_view> tokens) const;
    // DOMTokenList.boolean contains(DOMString token)
    bool contains(std::string_view token) const;
};
