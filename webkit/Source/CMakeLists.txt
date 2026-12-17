# -----------------------------------------------------------------------------
# Add module directories
# -----------------------------------------------------------------------------
if (USE_APPLE_INTERNAL_SDK)
    add_subdirectory(../../Internal/WebKit/WebKitAdditions ${CMAKE_BINARY_DIR}/WebKitAdditions)
endif ()

add_subdirectory(bmalloc)
add_subdirectory(WTF)

if (USE_CAPSTONE)
    add_subdirectory(ThirdParty/capstone)
endif ()

if (USE_SYSTEM_UNIFDEF)
  find_package(Unifdef REQUIRED)
else ()
  add_subdirectory(ThirdParty/unifdef)
endif ()

if (NOT MARGEN)
    # Margen has no JavaScript engine (M7).
    add_subdirectory(JavaScriptCore)
endif ()

if (ENABLE_WEBGL OR USE_ANGLE_EGL)
    add_subdirectory(ThirdParty/ANGLE)
endif ()

if (ENABLE_API_TESTS)
    add_subdirectory(ThirdParty/gtest)
endif ()

if (USE_XDGMIME)
    add_subdirectory(ThirdParty/xdgmime)
endif ()

# dav1d must be declared before libwebrtc and WebCore so target_link_libraries can resolve it.
if (ENABLE_AV1)
    add_subdirectory(ThirdParty/dav1d)
endif ()

if (USE_LIBWEBRTC)
    add_subdirectory(ThirdParty/libwebrtc)
    include_directories(${CMAKE_CURRENT_BINARY_DIR}/ThirdParty/libwebrtc)
endif ()

if (USE_SKIA)
    # Skia is the margen-skia crate's (crates/margen-skia/native/Source/ThirdParty/skia), so webkit/ alone has no
    # ThirdParty/skia. scripts/margen-vendor reassembles the engine tree with the crates' files back at their
    # upstream paths, which puts Skia here; configuring webkit/ on its own does not work.
    add_subdirectory(ThirdParty/skia)
endif ()

if (USE_SYSTEM_SYSPROF_CAPTURE)
    find_package(SysProfCapture)
    if (NOT SysProfCapture_FOUND)
        message(FATAL_ERROR "system libsysprof-capture-4 not found, "
                            "consider using USE_SYSTEM_SYSPROF_CAPTURE=NO")
    endif ()
elseif (USE_SYSPROF_CAPTURE)
    add_subdirectory(ThirdParty/libsysprof-capture)
endif ()

if (ENABLE_WEBINSPECTORUI)
    add_subdirectory(WebInspectorUI)
endif ()

if (ENABLE_WEBCORE)
    add_subdirectory(WebCore)
endif ()

if (ENABLE_WEBKIT_LEGACY)
    add_subdirectory(WebKitLegacy)
endif ()

if (ENABLE_WEBKIT)
    add_subdirectory(WebKit)
endif ()

if (ENABLE_WEBDRIVER)
    add_subdirectory(WebDriver)
endif ()

if (ENABLE_WEBGPU)
    add_subdirectory(WebGPU)
endif ()

# margen: embedding library, tools and tests (after WebCore so its targets exist).
if (MARGEN)
    add_subdirectory(Margen)
endif ()

WEBKIT_INCLUDE_CONFIG_FILES_IF_EXISTS()
