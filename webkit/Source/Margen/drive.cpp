// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// margen_drive: a scriptable driver for poking at a page through the public API (development tool).
// Reads commands from standard input, one per line:
//   load FILE [WxH]      load an HTML file (default viewport 400x300)
//   dump                 print the layout text
//   click X Y [COUNT]    mouse down and up
//   down X Y | up X Y | move X Y
//   key NAME             key down and up ("Enter", "Tab", "a", ...)
//   type TEXT            type characters
//   wheel X Y DX DY      wheel
//   focus ID | showpicker ID | scrollto X Y | sel | copy | cut | paste | selectall
//   comp TEXT | commit TEXT | cancelcomp | focused | media dark|light|print|screen|reduce|noreduce
//   pixel X Y | setfocus 0|1 | seek MS | fragment NAME | pickers | complete ID VALUE | cancelpicker ID | clipboard TEXT
// Output goes to standard output; picker requests and host callbacks are printed as they happen.

#include "FileProvider.h"
#include "MargenResources.h"
#include "RenderPage.h"
#include "margen/margen.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace Margen;

namespace {

std::string readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

std::string gClipboard;
bool gHasClipboard = false;

void onPicker(void*, const PickerRequest* request)
{
    std::printf("[picker] id=%u kind=%d rect=%g,%g,%g,%g multiple=%d accept='%s' color='%s' inputType='%s' value='%s' selected=%d options=", request->id, static_cast<int>(request->kind),
        request->x, request->y, request->width, request->height, request->multiple, request->accept, request->color, request->inputType, request->value, request->selectedIndex);
    for (int i = 0; i < request->optionCount; ++i)
        std::printf("%s'%s'", i ? "," : "", request->optionLabels[i]);
    std::printf("\n");
}

void onFocusChange(void*, PageId, bool textInput, int x, int y, int w, int h)
{
    std::printf("[focus] textInput=%d rect=%d,%d,%d,%d\n", textInput, x, y, w, h);
}

void onNavigate(void*, const NavigationRequest* request)
{
    std::printf("[navigate] %s target=%s\n", request->url, request->target);
}

void onClipboardWrite(void*, const char* text, const char* html)
{
    std::printf("[clipboard write] text='%s' html='%s'\n", text, html);
}

const char* clipboardRead(void*)
{
    return gHasClipboard ? gClipboard.c_str() : nullptr;
}

} // namespace

int main()
{
    Engine& engine = toolEngine();
    HostClient client;
    client.onPicker = onPicker;
    client.onFocusChange = onFocusChange;
    client.onNavigate = onNavigate;
    client.onClipboardWrite = onClipboardWrite;
    client.clipboardReadText = clipboardRead;
    engine.setHostClient(client);
    // Resources come from files under the current directory, served as http://app.test/<path>.
    Margen::setResourceProvider(Margen::makeFileProvider(std::filesystem::current_path().string(), "http://app.test"));

    std::unique_ptr<Page> page;
    MediaFeatures media;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string command;
        in >> command;
        if (command.empty() || command[0] == '#')
            continue;
        std::string rest;
        std::getline(in >> std::ws, rest);
        std::istringstream args(rest);
        std::printf("> %s\n", line.c_str());
        if (command == "load") {
            std::string path;
            int width = 400, height = 300;
            args >> path;
            std::string size;
            if (args >> size)
                std::sscanf(size.c_str(), "%dx%d", &width, &height);
            page.reset();
            page = engine.createPage("drive", width, height, 1.0f);
            std::string content = readFile(path);
            bool xml = path.size() > 6 && path.substr(path.size() - 6) == ".xhtml";
            std::printf("loaded: %d\n", page->loadHTML(content, "http://app.test/" + path, xml ? "application/xhtml+xml" : "text/html"));
            continue;
        }
        if (!page) {
            std::printf("no page\n");
            continue;
        }
        double a = 0, b = 0, c = 0, d = 0;
        if (command == "ax")
            std::printf("%s", page->accessibilityTree().c_str());
        else if (command == "dump")
            std::printf("%s\n", page->dumpLayout().c_str());
        else if (command == "click" || command == "down" || command == "up" || command == "move") {
            int count = 1;
            args >> a >> b >> count;
            if (command == "click") {
                page->mouseEvent(MouseAction::Down, a, b, MouseButton::Left, 0, count);
                page->mouseEvent(MouseAction::Up, a, b, MouseButton::Left, 0, count);
            } else
                page->mouseEvent(command == "down" ? MouseAction::Down : command == "up" ? MouseAction::Up : MouseAction::Move, a, b, MouseButton::Left, 0, 1);
        } else if (command == "key") {
            std::string key = rest;
            std::printf("handled=%d\n", page->keyEvent(KeyAction::Down, key));
            page->keyEvent(KeyAction::Up, key);
        } else if (command == "type") {
            for (char ch : rest) {
                page->keyEvent(KeyAction::Down, std::string(1, ch));
                page->keyEvent(KeyAction::Up, std::string(1, ch));
            }
        } else if (command == "wheel") {
            args >> a >> b >> c >> d;
            std::printf("handled=%d\n", page->wheelEvent(a, b, c, d));
        } else if (command == "focus")
            std::printf("focus=%d\n", page->focusElement(rest));
        else if (command == "showpicker")
            std::printf("showPicker=%d\n", page->showPicker(rest));
        else if (command == "scrollto") {
            args >> a >> b;
            page->scrollTo(a, b);
            page->scrollPosition(a, b);
            std::printf("scroll=%g,%g\n", a, b);
        } else if (command == "sel")
            std::printf("selected='%s'\n", page->selectedText().c_str());
        else if (command == "copy")
            std::printf("copy=%d\n", page->copy());
        else if (command == "cut")
            std::printf("cut=%d\n", page->cut());
        else if (command == "paste")
            std::printf("paste=%d\n", page->paste());
        else if (command == "selectall")
            std::printf("selectAll=%d\n", page->selectAll());
        else if (command == "comp")
            std::printf("comp=%d\n", page->setComposition(rest, static_cast<unsigned>(rest.size())));
        else if (command == "commit")
            std::printf("commit=%d\n", page->commitComposition(rest));
        else if (command == "cancelcomp")
            std::printf("cancel=%d\n", page->cancelComposition());
        else if (command == "focused")
            std::printf("focused='%s'\n", page->focusedElementId().c_str());
        else if (command == "media") {
            if (rest == "dark")
                media.colorScheme = MediaFeatures::ColorScheme::Dark;
            else if (rest == "light")
                media.colorScheme = MediaFeatures::ColorScheme::Light;
            else if (rest == "print")
                media.mediaType = MediaFeatures::MediaType::Print;
            else if (rest == "screen")
                media.mediaType = MediaFeatures::MediaType::Screen;
            else if (rest == "reduce")
                media.reducedMotion = true;
            else if (rest == "noreduce")
                media.reducedMotion = false;
            page->setMediaFeatures(media);
        } else if (command == "seek") {
            args >> a;
            std::printf("moved=%d\n", page->seekAnimations(a));
        } else if (command == "fragment")
            std::printf("fragment=%d\n", page->scrollToFragment(rest));
        else if (command == "complete") {
            unsigned id = 0;
            args >> id;
            std::string value;
            std::getline(args >> std::ws, value);
            PickerResult result;
            result.value = value.c_str();
            result.index = std::atoi(value.c_str());
            if (!value.empty() && value[0] == '/')
                result.paths.push_back(value);
            std::printf("complete=%d\n", page->completePicker(id, result));
        } else if (command == "cancelpicker") {
            unsigned id = 0;
            args >> id;
            std::printf("cancel=%d\n", page->cancelPicker(id));
        } else if (command == "clipboard") {
            gClipboard = rest;
            gHasClipboard = true;
        } else if (command == "pixel") {
            args >> a >> b;
            Bitmap bitmap;
            if (page->paint(bitmap) && a >= 0 && a < bitmap.width && b >= 0 && b < bitmap.height) {
                const uint8_t* p = &bitmap.rgba[(static_cast<size_t>(b) * bitmap.width + static_cast<size_t>(a)) * 4];
                std::printf("pixel=%d,%d,%d,%d\n", p[0], p[1], p[2], p[3]);
            }
        } else if (command == "setfocus") {
            page->setFocused(rest == "1");
        } else if (command == "standards") {
            page->setForceStandardsMode(rest != "off");
        } else
            std::printf("unknown command\n");
        std::fflush(stdout);
    }
    return 0;
}
