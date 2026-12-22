// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The test interface of fixture.h, written the way generated glue is written: C++ classes reference counted
// with WTF::RefCounted, exposed through MARGEN_DECLARE_HANDLE and the helpers of margen/abi_glue.h.
#include "config.h"
#include "fixture.h"

#include <margen/abi_glue.h>
#include <wtf/text/StringBuilder.h>

namespace {

size_t liveObjects;

class TestRoot : public WTF::RefCounted<TestRoot> {
public:
    static WTF::Ref<TestRoot> create() { return WTF::adoptRef(*new TestRoot); }
    virtual ~TestRoot() { --liveObjects; }
    virtual bool isTestObject() const { return false; }

protected:
    TestRoot() { ++liveObjects; }
};

// A first base class so that the TestRoot part of a TestObject is not at its start, as with WebCore classes
// that inherit from several bases: the handle must be the TestRoot address, not the TestObject address.
class Padding {
public:
    virtual ~Padding() = default;
    uint64_t padding[2] { };
};

using TestCallback = margen::abi::Callback<margen_test_callback>;

class TestObject final : public Padding, public TestRoot {
public:
    static WTF::Ref<TestObject> create(const WTF::String& name) { return WTF::adoptRef(*new TestObject(name)); }

    bool isTestObject() const final { return true; }

    const WTF::String& name() const { return m_name; }
    void setName(const WTF::String& name) { m_name = name; }
    const WTF::String& nickname() const { return m_nickname; }
    void setNickname(const WTF::String& nickname) { m_nickname = nickname; }

    void setCallback(WTF::RefPtr<TestCallback>&& callback) { m_callback = WTF::move(callback); }
    TestCallback* callback() const { return m_callback.get(); }

private:
    explicit TestObject(const WTF::String& name)
        : m_name(name)
    {
    }

    WTF::String m_name;
    WTF::String m_nickname;
    WTF::RefPtr<TestCallback> m_callback;
};

// The checks a WebIDL setter would make, as ExceptionOr would report them.
margen_status validateName(const WTF::String& name)
{
    if (name.isEmpty())
        return margen::abi::setLastError(MARGEN_SYNTAX_ERR, "The name is empty."_s);
    if (name.find(isASCIIWhitespace<char16_t>) != WTF::notFound)
        return margen::abi::setLastError(MARGEN_INVALID_CHARACTER_ERR, "The name contains whitespace."_s);
    return MARGEN_OK;
}

} // namespace

MARGEN_DECLARE_HANDLE(margen_test_root, TestRoot, TestRoot)
MARGEN_DECLARE_HANDLE(margen_test_object, TestObject, TestRoot)

MARGEN_DEFINE_RETAIN_RELEASE(margen_test_root)
MARGEN_DEFINE_RETAIN_RELEASE(margen_test_object)

using margen::abi::unwrap;

extern "C" {

margen_test_object* margen_test_object_downcast(margen_test_root* root)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_downcast, root);
    auto& object = unwrap(root);
    if (!object.isTestObject())
        return nullptr;
    return margen::abi::toHandle<margen_test_object>(static_cast<TestObject&>(object));
}

margen_test_root* margen_test_root_new(void)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_root_new);
    return margen::abi::adopt<margen_test_root>(TestRoot::create());
}

margen_status margen_test_object_new(margen_str name, margen_test_object** result)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_new, name, result);
    auto string = margen::abi::toString(name);
    if (auto status = validateName(string))
        return status;
    *result = margen::abi::adopt<margen_test_object>(TestObject::create(string));
    return MARGEN_OK;
}

margen_string margen_test_object_name(margen_test_object* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_name, self);
    return margen::abi::toOwned(unwrap(self).name());
}

margen_status margen_test_object_set_name(margen_test_object* self, margen_str name)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_set_name, self, name);
    auto string = margen::abi::toString(name);
    if (auto status = validateName(string))
        return status;
    unwrap(self).setName(string);
    return MARGEN_OK;
}

margen_string margen_test_object_nickname(margen_test_object* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_nickname, self);
    return margen::abi::toOwned(unwrap(self).nickname());
}

margen_status margen_test_object_set_nickname(margen_test_object* self, margen_str nickname)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_set_nickname, self, nickname);
    unwrap(self).setNickname(margen::abi::toString(nickname));
    return MARGEN_OK;
}

margen_status margen_test_object_name_parts(margen_test_object* self, margen_string_array* result)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_name_parts, self, result);
    auto parts = unwrap(self).name().split('-');
    *result = margen::abi::toOwnedArray(parts.span());
    return MARGEN_OK;
}

margen_string margen_test_join(margen_str_slice parts)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_join, parts);
    WTF::StringBuilder builder;
    bool first = true;
    for (auto& part : margen::abi::toStringVector(parts)) {
        if (!first)
            builder.append('-');
        builder.append(part);
        first = false;
    }
    return margen::abi::toOwned(builder.toString());
}

margen_test_object* margen_test_object_self(margen_test_object* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_self, self);
    return margen::abi::share<margen_test_object>(unwrap(self));
}

void margen_test_object_set_callback(margen_test_object* self, margen_test_callback callback)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_set_callback, self, callback);
    unwrap(self).setCallback(TestCallback::create(callback));
}

void margen_test_object_clear_callback(margen_test_object* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_clear_callback, self);
    unwrap(self).setCallback(nullptr);
}

margen_status margen_test_object_fire(margen_test_object* self, int32_t value)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_fire, self, value);
    auto& object = unwrap(self);
    // Keep the object and the callback alive while the callback runs: it may release its handles or replace
    // the callback (re-entrancy is allowed).
    WTF::Ref protectedObject { object };
    WTF::RefPtr callback = object.callback();
    if (!callback)
        return margen::abi::setLastError(MARGEN_NOT_FOUND_ERR, "No callback is set."_s);
    (*callback)(self, value);
    return MARGEN_OK;
}

uint32_t margen_test_root_ref_count(margen_test_root* root)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_root_ref_count, root);
    return unwrap(root).refCount();
}

size_t margen_test_live_objects(void)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_live_objects);
    return liveObjects;
}

bool margen_test_object_handle_is_root_address(margen_test_object* self)
{
    MARGEN_ON_DOCUMENT_THREAD(margen_test_object_handle_is_root_address, self);
    auto& object = unwrap(self);
    void* rootAddress = static_cast<TestRoot*>(&object);
    void* objectAddress = &object;
    return static_cast<void*>(self) == rootAddress && rootAddress != objectAddress;
}

} // extern "C"
