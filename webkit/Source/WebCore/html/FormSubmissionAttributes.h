// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <wtf/Forward.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>
namespace WebCore {
enum FormSubmissionTrigger : unsigned { SubmittedByJavaScript, NotSubmittedByJavaScript };
using StringPairVector = Vector<std::pair<String, String>>;
enum class FormSubmissionMethod : uint8_t { Get, Post, Dialog };

class FormSubmissionAttributes {
    using Method = FormSubmissionMethod;
public:
    Method method() const { return m_method; }
    static Method parseMethodType(const String&);
    void updateMethodType(const String&);
    static ASCIILiteral methodString(Method);

    const String& action() const LIFETIME_BOUND { return m_action; }
    void parseAction(const String&);

    const AtomString& target() const LIFETIME_BOUND { return m_target; }
    void setTarget(const AtomString& target) { m_target = target; }

    const String& encodingType() const LIFETIME_BOUND { return m_encodingType; }
    static String parseEncodingType(const String&);
    void updateEncodingType(const String&);
    bool isMultiPartForm() const { return m_isMultiPartForm; }

    const String& acceptCharset() const LIFETIME_BOUND { return m_acceptCharset; }
    void setAcceptCharset(const String& value) { m_acceptCharset = value; }

private:
    Method m_method { Method::Get };
    bool m_isMultiPartForm { false };
    String m_action;
    AtomString m_target;
    String m_encodingType { "application/x-www-form-urlencoded"_s };
    String m_acceptCharset;
};


}
