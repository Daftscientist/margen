// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The engine side tested in C++: documents whose requester is a HostResourceRequester, asked for style sheets, @import
// sheets, fonts and images the way WebKit's elements and style code ask, with a hook that serves a small fake site.
// Run by tests/engine.rs on the engine thread; each test returns the number of failed checks.
#include "config.h"
#include "HostResourceRequester.h"

#include "CachedCSSStyleSheet.h"
#include "CachedFont.h"
#include "CachedImage.h"
#include "CachedResourceRequest.h"
#include "CachedStyleSheetImport.h"
#include "ContentSecurityPolicy.h"
#include "Document.h"
#include "HTMLDocument.h"
#include "ResourceError.h"
#include "ResourceRequest.h"
#include "Settings.h"
#include "StyleSheetContentsClient.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace WebCore;
using Margen::HostResourceRequester;

extern "C" {
int margen_loader_engine_test_style_sheets(void);
int margen_loader_engine_test_fonts_and_cors(void);
int margen_loader_engine_test_images_and_data_urls(void);
int margen_loader_engine_test_content_security_policy(void);
int margen_loader_engine_test_redirects(void);
int margen_loader_engine_test_without_hook(void);
int margen_loader_engine_test_controls_in_a_page(void);
int margen_loader_engine_test_record_then_replay(void);
}

namespace {

int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::fprintf(stderr, "engine_fixture.cpp:%d: check failed: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (0)

// The fake site, and what it was asked.
struct Site {
    std::vector<std::string> asked;
    std::vector<std::string> origins; // the Origin header of each request, or "-"
};

margen_str str(const char* text) { return margen_str { text, std::strlen(text) }; }

std::string readRequest(const margen_load_request* request, size_t (*copy)(const margen_load_request*, char*, size_t))
{
    size_t length = copy(request, nullptr, 0);
    std::string text(length, '\0');
    copy(request, text.data(), length);
    return text;
}

void answer(margen_load_reply* reply, uint16_t status, const char* contentType, const std::string& body, std::vector<std::pair<const char*, const char*>> headers = { })
{
    margen_load_response* response = margen_load_response_new(status);
    if (contentType)
        margen_load_response_set_header(response, str("Content-Type"), str(contentType));
    for (auto& [name, value] : headers)
        margen_load_response_set_header(response, str(name), str(value));
    margen_load_response_set_body(response, reinterpret_cast<const uint8_t*>(body.data()), body.size());
    margen_load_reply_send(reply, response);
}

// A 1x1 transparent PNG.
const unsigned char png[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x00, 0x01,
    0x00, 0x00, 0x05, 0x00, 0x01, 0x0d, 0x0a, 0x2d, 0xb4, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

void serve(void* userData, const margen_load_request* request, margen_load_reply* reply)
{
    auto& site = *static_cast<Site*>(userData);
    std::string url = readRequest(request, margen_load_request_url);
    site.asked.push_back(url);
    size_t originLength = margen_load_request_header(request, str("Origin"), nullptr, 0);
    if (originLength == MARGEN_LOAD_ABSENT)
        site.origins.push_back("-");
    else {
        std::string origin(originLength, '\0');
        margen_load_request_header(request, str("Origin"), origin.data(), originLength);
        site.origins.push_back(origin);
    }

    if (url == "https://example.com/a.css")
        answer(reply, 200, "text/css", "@import url(b.css); p { color: green }");
    else if (url == "https://example.com/b.css")
        answer(reply, 200, "text/css", "q { color: blue }");
    else if (url == "https://example.com/redirect.css")
        answer(reply, 302, nullptr, "", { { "Location", "/b.css" } });
    else if (url == "https://example.com/loop.css")
        answer(reply, 302, nullptr, "", { { "Location", "/loop.css" } });
    else if (url == "https://example.com/to-fonts")
        answer(reply, 302, nullptr, "", { { "Location", "https://fonts.example/open.woff2" } });
    else if (url == "https://fonts.example/closed.woff2")
        answer(reply, 200, "font/woff2", "wOF2 closed");
    else if (url == "https://fonts.example/open.woff2")
        answer(reply, 200, "font/woff2", "wOF2 open", { { "Access-Control-Allow-Origin", "*" } });
    else if (url == "https://fonts.example/mine.woff2")
        answer(reply, 200, "font/woff2", "wOF2 mine", { { "Access-Control-Allow-Origin", "https://example.com" } });
    else if (url == "https://example.com/same.woff2")
        answer(reply, 200, "font/woff2", "wOF2 same");
    else if (url == "https://example.com/i.png")
        answer(reply, 200, "image/png", std::string(reinterpret_cast<const char*>(png), sizeof png));
    else if (url == "https://images.example/i.png")
        answer(reply, 200, "image/png", std::string(reinterpret_cast<const char*>(png), sizeof png));
    else
        answer(reply, 404, "text/plain", "not here");
}

// A document at https://example.com/page.html with the origin of its URL and a requester that asks `site`.
struct Page {
    Ref<Document> document;
    Ref<HostResourceRequester> requester;
};

// The same page with any hook (controls, a replay); a null hook is a page with no hook. The hook is not taken.
Page makePageWithHook(margen_load_hook* hook, HostResourceRequester::Policy policy = { })
{
    Ref settings = Settings::create();
    Ref<Document> document = HTMLDocument::create(HTMLDocument::HostConstruction { }, nullptr, settings.get(), URL { "https://example.com/page.html"_s });
    HostResourceRequester::giveDocumentTheOriginOfItsURL(document);
    margen_loader* loader = hook ? margen_loader_new(hook) : nullptr;
    Ref requester = HostResourceRequester::create(document, loader, policy);
    return { WTF::move(document), WTF::move(requester) };
}

// A hook that serves `site` (a new reference).
margen_load_hook* siteHook(Site& site)
{
    return margen_load_hook_new(serve, &site, nullptr);
}

Page makePage(Site* site, HostResourceRequester::Policy policy = { })
{
    if (!site)
        return makePageWithHook(nullptr, policy);
    margen_load_hook* hook = siteHook(*site);
    auto page = makePageWithHook(hook, policy);
    margen_load_hook_release(hook);
    return page;
}

CachedResourceRequest request(const char* url, FetchOptions::Mode mode = FetchOptions::Mode::NoCors)
{
    auto options = ResourceRequester::defaultOptions();
    options.mode = mode;
    return CachedResourceRequest { ResourceRequest { URL { String::fromUTF8(url) } }, options };
}

String text(const CachedCSSStyleSheet& sheet)
{
    return sheet.sheetText(CachedCSSStyleSheet::MIMETypeCheckHint::Strict);
}

// Polls until nothing is pending (the fake site answers at once, so one round is enough; a few are allowed).
void settle(HostResourceRequester& requester)
{
    for (int i = 0; i < 10 && requester.pendingCount(); ++i)
        requester.poll();
}

// What an @import rule gives requestCSSImport, observed.
class ImportClient final : public CSSImportFetchClient, public CanMakeCheckedPtr<ImportClient> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(ImportClient);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(ImportClient);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<ImportClient>);
    void importedSheetAvailable(const String& href, const URL& baseURL, ASCIILiteral, const CSSImportFetch& fetch) final
    {
        m_href = href;
        m_baseURL = baseURL;
        m_text = fetch.sheetText(true);
        ++m_calls;
    }
    void ref() const final { }
    void deref() const final { }

    String m_href;
    URL m_baseURL;
    String m_text;
    int m_calls { 0 };
};

} // namespace

int margen_loader_engine_test_style_sheets(void)
{
    failures = 0;
    Site site;
    {
        auto page = makePage(&site);
        auto result = page.requester->requestCSSStyleSheet(request("https://example.com/a.css"));
        CHECK(!!result);
        if (!result)
            return failures;
        Ref sheet = result.value();
        CHECK(sheet->isLoading());
        CHECK(page.requester->pendingCount() == 1);
        page.requester->poll();
        CHECK(!sheet->isLoading());
        CHECK(sheet->status() == CachedResource::Cached);
        CHECK(text(sheet) == "@import url(b.css); p { color: green }"_s);
        CHECK(sheet->response().mimeType() == "text/css"_s);
        CHECK(page.requester->pendingCount() == 0);
        CHECK(site.asked.size() == 1 && site.asked[0] == "https://example.com/a.css");
        CHECK(site.origins[0] == "-"); // same-origin: no Origin header

        // @import, as StyleRuleImport asks it.
        ImportClient client;
        CSSImportRequest importRequest;
        RefPtr fetch = requestCSSImport(page.requester.get(), URL { "https://example.com/b.css"_s }, importRequest, client);
        CHECK(!!fetch);
        if (fetch) {
            fetch->start();
            settle(page.requester);
            CHECK(client.m_calls == 1);
            CHECK(client.m_text == "q { color: blue }"_s);
            CHECK(!fetch->errorOccurred());
            fetch->stop();
        }
        CHECK(site.asked.size() == 2 && site.asked[1] == "https://example.com/b.css");

        // A 404 is an error, as SubresourceLoader makes it.
        auto missing = page.requester->requestCSSStyleSheet(request("https://example.com/missing.css"));
        CHECK(!!missing);
        if (missing) {
            Ref missingSheet = missing.value();
            settle(page.requester);
            CHECK(missingSheet->errorOccurred());
        }
    }
    return failures;
}

int margen_loader_engine_test_fonts_and_cors(void)
{
    failures = 0;
    Site site;
    {
        auto page = makePage(&site);
        auto load = [&](const char* url) -> RefPtr<CachedFont> {
            auto result = page.requester->requestFont(request(url), false);
            CHECK(!!result);
            if (!result)
                return nullptr;
            Ref font = result.value();
            CHECK(font->stillNeedsLoad()); // fonts wait for the font loader
            page.requester->beginLoadFont(font);
            settle(page.requester);
            return font;
        };

        // Cross-origin without Access-Control-Allow-Origin: refused, as a browser refuses it.
        RefPtr closed = load("https://fonts.example/closed.woff2");
        CHECK(closed && closed->errorOccurred());
        CHECK(closed && closed->resourceError().isAccessControl());
        CHECK(site.origins.back() == "https://example.com");

        RefPtr open = load("https://fonts.example/open.woff2");
        CHECK(open && open->status() == CachedResource::Cached && !open->errorOccurred());

        RefPtr mine = load("https://fonts.example/mine.woff2");
        CHECK(mine && mine->status() == CachedResource::Cached);

        RefPtr same = load("https://example.com/same.woff2");
        CHECK(same && same->status() == CachedResource::Cached);
        CHECK(site.origins.back() == "-");
    }
    {
        // With cors=False the engine does not check: the cross-origin font loads.
        auto page = makePage(&site, { .cors = false, .csp = true });
        auto result = page.requester->requestFont(request("https://fonts.example/closed.woff2"), false);
        CHECK(!!result);
        if (result) {
            Ref font = result.value();
            page.requester->beginLoadFont(font);
            settle(page.requester);
            CHECK(font->status() == CachedResource::Cached);
        }
    }
    return failures;
}

int margen_loader_engine_test_images_and_data_urls(void)
{
    failures = 0;
    Site site;
    {
        auto page = makePage(&site);
        auto result = page.requester->requestImage(request("https://example.com/i.png"), ImageLoading::Immediate);
        CHECK(!!result && result.value());
        if (result && result.value()) {
            RefPtr image = result.value();
            settle(page.requester);
            CHECK(image->status() == CachedResource::Cached);
            CHECK(image->encodedSize() == sizeof png);
        }
        // An image without crossorigin is a no-cors request: it loads cross-origin with no check.
        auto other = page.requester->requestImage(request("https://images.example/i.png"), ImageLoading::Immediate);
        CHECK(!!other && other.value());
        if (other && other.value()) {
            RefPtr image = other.value();
            settle(page.requester);
            CHECK(image->status() == CachedResource::Cached);
            CHECK(image->isCrossOrigin());
        }
        // An image with crossorigin is a CORS request, refused without the header.
        auto cors = page.requester->requestImage(request("https://images.example/i.png", FetchOptions::Mode::Cors), ImageLoading::Immediate);
        if (cors && cors.value()) {
            RefPtr image = cors.value();
            settle(page.requester);
            CHECK(image->errorOccurred());
        } else
            CHECK(false);

        // data: URLs are decoded by the engine; the hook is not asked.
        size_t asked = site.asked.size();
        auto data = page.requester->requestCSSStyleSheet(request("data:text/css,p%20%7B%20color:%20red%20%7D"));
        CHECK(!!data);
        if (data) {
            Ref sheet = data.value();
            CHECK(sheet->status() == CachedResource::Cached);
            CHECK(text(sheet) == "p { color: red }"_s);
        }
        CHECK(site.asked.size() == asked);
    }
    return failures;
}

int margen_loader_engine_test_content_security_policy(void)
{
    failures = 0;
    Site site;
    {
        auto page = makePage(&site);
        page.document->setContentSecurityPolicy(makeUnique<ContentSecurityPolicy>(URL { page.document->url() }, page.document.get()));
        page.document->contentSecurityPolicy()->didReceiveHeader("style-src 'self'; font-src https://fonts.example"_s, ContentSecurityPolicyHeaderType::Enforce, ContentSecurityPolicy::PolicyFrom::HTTPHeader, String { });

        auto refused = page.requester->requestCSSStyleSheet(request("https://elsewhere.example/a.css"));
        CHECK(!refused);
        CHECK(!refused && refused.error().isAccessControl());
        auto allowed = page.requester->requestCSSStyleSheet(request("https://example.com/b.css"));
        CHECK(!!allowed);
        auto font = page.requester->requestFont(request("https://example.com/same.woff2"), false);
        CHECK(!font); // font-src allows only fonts.example
        settle(page.requester);
        CHECK(site.asked.size() == 1 && site.asked[0] == "https://example.com/b.css");

        // A redirect is checked again: same-origin style redirected nowhere else is fine.
        auto redirected = page.requester->requestCSSStyleSheet(request("https://example.com/redirect.css"));
        CHECK(!!redirected);
        settle(page.requester);
    }
    {
        // With csp=False the policy is not enforced.
        auto page = makePage(&site, { .cors = true, .csp = false });
        page.document->setContentSecurityPolicy(makeUnique<ContentSecurityPolicy>(URL { page.document->url() }, page.document.get()));
        page.document->contentSecurityPolicy()->didReceiveHeader("style-src 'none'"_s, ContentSecurityPolicyHeaderType::Enforce, ContentSecurityPolicy::PolicyFrom::HTTPHeader, String { });
        CHECK(!!page.requester->requestCSSStyleSheet(request("https://example.com/b.css")));
        settle(page.requester);
    }
    return failures;
}

int margen_loader_engine_test_redirects(void)
{
    failures = 0;
    Site site;
    {
        auto page = makePage(&site);
        auto result = page.requester->requestCSSStyleSheet(request("https://example.com/redirect.css"));
        CHECK(!!result);
        if (result) {
            Ref sheet = result.value();
            settle(page.requester);
            CHECK(sheet->status() == CachedResource::Cached);
            CHECK(text(sheet) == "q { color: blue }"_s);
            CHECK(sheet->response().url().string() == "https://example.com/b.css"_s);
            CHECK(sheet->response().isRedirected());
        }
        CHECK(site.asked.size() == 2 && site.asked[1] == "https://example.com/b.css");

        auto loop = page.requester->requestCSSStyleSheet(request("https://example.com/loop.css"));
        if (loop) {
            Ref sheet = loop.value();
            settle(page.requester);
            for (int i = 0; i < 30 && page.requester->pendingCount(); ++i)
                page.requester->poll();
            CHECK(sheet->errorOccurred());
            CHECK(sheet->resourceError().localizedDescription().contains("more than 20 redirects"_s));
        } else
            CHECK(false);

        // A same-origin font redirected to another origin is checked there: open.woff2 allows any origin.
        auto font = page.requester->requestFont(request("https://example.com/to-fonts"), false);
        if (font) {
            Ref cachedFont = font.value();
            page.requester->beginLoadFont(cachedFont);
            settle(page.requester);
            CHECK(cachedFont->status() == CachedResource::Cached);
            CHECK(cachedFont->isCrossOrigin());
        } else
            CHECK(false);
    }
    return failures;
}

int margen_loader_engine_test_without_hook(void)
{
    failures = 0;
    {
        auto page = makePage(nullptr);
        auto result = page.requester->requestCSSStyleSheet(request("https://example.com/a.css"));
        CHECK(!!result);
        if (result) {
            Ref sheet = result.value();
            CHECK(sheet->errorOccurred());
            CHECK(sheet->resourceError().localizedDescription().contains("without a load hook"_s));
        }
        CHECK(page.requester->pendingCount() == 0);
        auto data = page.requester->requestCSSStyleSheet(request("data:text/css,a%7Bb:c%7D"));
        CHECK(!!data && data.value()->status() == CachedResource::Cached);
    }
    return failures;
}

namespace {

// How one load ended, in words: the status, type and size of what loaded, or the error.
String describe(const CachedResource& resource)
{
    if (resource.errorOccurred())
        return makeString("error: "_s, resource.resourceError().localizedDescription());
    if (resource.status() != CachedResource::Cached)
        return "not loaded"_s;
    auto& response = resource.response();
    return makeString(response.httpStatusCode(), ' ', response.mimeType(), ' ', resource.encodedSize(), " bytes"_s);
}

// What a page got from its subresources: a style sheet with an @import, a cross-origin font that allows any origin,
// and an image. Two loads of the same page compare equal when the engine applied the same answers.
struct PageResult {
    String sheet;
    String imported;
    String font;
    String image;
    bool operator==(const PageResult&) const = default;
};

PageResult loadPage(Page& page)
{
    PageResult result;
    if (auto sheet = page.requester->requestCSSStyleSheet(request("https://example.com/a.css"))) {
        Ref resource = sheet.value();
        settle(page.requester);
        result.sheet = makeString(describe(resource), ": "_s, resource->errorOccurred() ? String { } : text(resource));
    } else
        result.sheet = makeString("refused: "_s, sheet.error().localizedDescription());

    ImportClient client;
    CSSImportRequest importRequest;
    if (RefPtr fetch = requestCSSImport(page.requester.get(), URL { "https://example.com/b.css"_s }, importRequest, client)) {
        fetch->start();
        settle(page.requester);
        result.imported = fetch->errorOccurred() ? "error"_s : client.m_text;
        fetch->stop();
    }

    if (auto font = page.requester->requestFont(request("https://fonts.example/open.woff2"), false)) {
        Ref resource = font.value();
        page.requester->beginLoadFont(resource);
        settle(page.requester);
        result.font = makeString(describe(resource), ", Access-Control-Allow-Origin "_s, resource->response().httpHeaderField(HTTPHeaderName::AccessControlAllowOrigin));
    } else
        result.font = makeString("refused: "_s, font.error().localizedDescription());

    if (auto image = page.requester->requestImage(request("https://example.com/i.png"), ImageLoading::Immediate); image && image.value()) {
        RefPtr resource = image.value();
        settle(page.requester);
        result.image = describe(*resource);
    } else
        result.image = "refused"_s;
    return result;
}

// Loads `url` as a style sheet and gives how it ended.
String loadSheet(Page& page, const char* url)
{
    auto result = page.requester->requestCSSStyleSheet(request(url));
    if (!result)
        return makeString("refused: "_s, result.error().localizedDescription());
    Ref sheet = result.value();
    for (int i = 0; i < 30 && page.requester->pendingCount(); ++i)
        page.requester->poll();
    return describe(sheet);
}

// Controls around the fake site, set up by `configure`, as a hook (a new reference) and the controls themselves.
struct Controlled {
    margen_load_controls* controls;
    margen_load_hook* hook;
};

template<typename Configure>
Controlled controlled(Site& site, Configure&& configure)
{
    margen_load_hook* inner = siteHook(site);
    margen_load_controls* controls = margen_load_controls_new(inner);
    margen_load_hook_release(inner);
    configure(controls);
    return { controls, margen_load_controls_hook(controls) };
}

void release(Controlled& controlled)
{
    margen_load_hook_release(controlled.hook);
    margen_load_controls_release(controlled.controls);
}

} // namespace

// The controls wrapper between a page and its hook: private addresses, rules and limits act on the engine's requests.
int margen_loader_engine_test_controls_in_a_page(void)
{
    failures = 0;
    {
        // Private and local addresses are refused by default, before the site is asked; public ones load.
        Site site;
        auto wrapped = controlled(site, [](margen_load_controls*) { });
        {
            auto page = makePageWithHook(wrapped.hook);
            for (const char* url : { "http://127.0.0.1/a.css", "http://localhost:8080/a.css", "http://192.168.1.20/a.css", "http://[::1]/a.css", "http://169.254.169.254/latest/meta-data", "http://0x7f.1/a.css" }) {
                String outcome = loadSheet(page, url);
                if (!outcome.contains("private and local addresses are refused"_s)) {
                    std::fprintf(stderr, "%s: %s\n", url, outcome.utf8().data());
                    CHECK(false);
                }
            }
            CHECK(site.asked.empty());
            CHECK(loadSheet(page, "https://example.com/b.css") == "200 text/css 17 bytes"_s);
            CHECK(site.asked.size() == 1);
        }
        CHECK(margen_load_controls_log_count(wrapped.controls) == 7);
        CHECK(!margen_load_controls_log_loaded(wrapped.controls, 0));
        CHECK(margen_load_controls_log_error_kind(wrapped.controls, 0) == MARGEN_LOAD_ERROR_REFUSED);
        CHECK(margen_load_controls_log_loaded(wrapped.controls, 6));
        release(wrapped);
    }
    {
        // Allowing them lets the request through to the hook (the fake site answers 404 for it).
        Site site;
        auto wrapped = controlled(site, [](margen_load_controls* controls) { margen_load_controls_allow_private_addresses(controls, true); });
        {
            auto page = makePageWithHook(wrapped.hook);
            CHECK(loadSheet(page, "http://127.0.0.1/a.css").contains("status 404"_s));
            CHECK(site.asked.size() == 1);
        }
        release(wrapped);
    }
    {
        // Rules: fonts are denied, and only example.com is allowed.
        Site site;
        auto wrapped = controlled(site, [](margen_load_controls* controls) {
            margen_load_controls_allow(controls, margen_str { }, str("example.com"), margen_str { }, -1);
            margen_load_controls_deny(controls, margen_str { }, margen_str { }, margen_str { }, MARGEN_LOAD_KIND_FONT);
        });
        {
            auto page = makePageWithHook(wrapped.hook);
            PageResult result = loadPage(page);
            CHECK(result.sheet.startsWith("200 text/css"_s));
            CHECK(result.image.startsWith("200 image/png"_s));
            CHECK(result.font.contains("deny rule 1"_s));
            CHECK(loadSheet(page, "https://other.example/x.css").contains("no allow rule matches"_s));
            for (auto& url : site.asked)
                CHECK(url.find("fonts.example") == std::string::npos && url.find("other.example") == std::string::npos);
        }
        release(wrapped);
    }
    {
        // Limits: bytes per response, requests, and redirects, which the engine follows and the controls count.
        Site site;
        auto wrapped = controlled(site, [](margen_load_controls* controls) {
            margen_load_controls_limit(controls, MARGEN_LOAD_LIMIT_RESPONSE_BYTES, 20);
            margen_load_controls_limit(controls, MARGEN_LOAD_LIMIT_REDIRECTS, 0);
            margen_load_controls_limit(controls, MARGEN_LOAD_LIMIT_REQUESTS, 5);
        });
        {
            auto page = makePageWithHook(wrapped.hook);
            // Requests 1 to 6: a.css (38 bytes, too big), b.css, redirect.css and the b.css it redirects to (refused:
            // a redirect is a request too), b.css (the fifth), b.css (the sixth, over the limit).
            CHECK(loadSheet(page, "https://example.com/a.css").contains("over the limit of 20 bytes per response"_s));
            CHECK(loadSheet(page, "https://example.com/b.css") == "200 text/css 17 bytes"_s);
            CHECK(loadSheet(page, "https://example.com/redirect.css").contains("the limit of 0 redirects"_s));
            CHECK(loadSheet(page, "https://example.com/b.css") == "200 text/css 17 bytes"_s);
            CHECK(loadSheet(page, "https://example.com/b.css").contains("the limit of 5 requests"_s));
        }
        release(wrapped);
    }
    return failures;
}

// A page loaded through controls that record, then loaded again from the recording alone (saved to bytes and read
// back), gets the same answers applied, and the site is not asked again.
int margen_loader_engine_test_record_then_replay(void)
{
    failures = 0;
    Site site;
    margen_load_recording* recording = margen_load_recording_new();
    PageResult first;
    {
        auto wrapped = controlled(site, [&](margen_load_controls* controls) { margen_load_controls_record(controls, recording); });
        {
            auto page = makePageWithHook(wrapped.hook);
            first = loadPage(page);
        }
        release(wrapped);
    }
    CHECK(first.sheet == "200 text/css 38 bytes: @import url(b.css); p { color: green }"_s);
    CHECK(first.imported == "q { color: blue }"_s);
    CHECK(first.font == "200 font/woff2 9 bytes, Access-Control-Allow-Origin *"_s);
    CHECK(first.image.startsWith("200 image/png"_s));
    size_t asked = site.asked.size();
    CHECK(asked == 4);
    CHECK(margen_load_recording_count(recording) == 4);

    // Saved and read back, as a host keeps a recording between runs.
    std::vector<uint8_t> bytes(margen_load_recording_save(recording, nullptr, 0));
    margen_load_recording_save(recording, bytes.data(), bytes.size());
    margen_load_recording_release(recording);
    margen_load_recording* restored = nullptr;
    CHECK(margen_load_recording_load(bytes.data(), bytes.size(), &restored) == MARGEN_OK);
    if (!restored)
        return failures;

    margen_load_hook* replay = margen_load_recording_replay(restored);
    {
        auto page = makePageWithHook(replay);
        PageResult second = loadPage(page);
        CHECK(second == first);
        if (!(second == first))
            std::fprintf(stderr, "replayed: %s | %s | %s | %s\n", second.sheet.utf8().data(), second.imported.utf8().data(), second.font.utf8().data(), second.image.utf8().data());
        // What the recording does not hold is not found, never fetched.
        CHECK(loadSheet(page, "https://example.com/redirect.css").startsWith("error: "_s));
    }
    CHECK(site.asked.size() == asked);
    margen_load_hook_release(replay);
    margen_load_recording_release(restored);
    return failures;
}
