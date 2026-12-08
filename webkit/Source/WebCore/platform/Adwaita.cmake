list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
    "${WEBCORE_DIR}/platform/adwaita"

    "${WEBCORE_DIR}/platform/graphics/adwaita"

    "${WEBCORE_DIR}/rendering/adwaita"
)

list(APPEND WebCore_UNIFIED_SOURCE_LIST_FILES
    "platform/SourcesAdwaita.txt"
)

list(APPEND WebCore_PRIVATE_FRAMEWORK_HEADERS
    platform/adwaita/AdwaitaScrollbarPainter.h
    platform/adwaita/AdwaitaThemeState.h
    platform/adwaita/ScrollbarThemeAdwaita.h
    platform/adwaita/ThemeAdwaita.h

    platform/graphics/adwaita/Adwaita.h
    platform/graphics/adwaita/ButtonControlAdwaita.h
    platform/graphics/adwaita/ControlAdwaita.h
    platform/graphics/adwaita/ControlFactoryAdwaita.h
    platform/graphics/adwaita/InnerSpinButtonAdwaita.h
    platform/graphics/adwaita/MenuListAdwaita.h
    platform/graphics/adwaita/ProgressBarAdwaita.h
    platform/graphics/adwaita/SliderThumbAdwaita.h
    platform/graphics/adwaita/SliderTrackAdwaita.h
    platform/graphics/adwaita/TextFieldAdwaita.h
    platform/graphics/adwaita/ToggleButtonAdwaita.h

    rendering/adwaita/RenderThemeAdwaita.h
)

list(APPEND WebCore_USER_AGENT_STYLE_SHEETS
    ${WEBCORE_DIR}/css/themeAdwaita.css
)

