# Margen: network platform without a network layer (replaces Soup.cmake).
list(APPEND WebCore_PRIVATE_INCLUDE_DIRECTORIES
    "${WEBCORE_DIR}/platform/network/margen"
)

list(APPEND WebCore_UNIFIED_SOURCE_LIST_FILES
    "platform/SourcesMargen.txt"
)

list(APPEND WebCore_PRIVATE_FRAMEWORK_HEADERS
    platform/network/margen/AuthenticationChallenge.h
    platform/network/margen/CertificateInfo.h
    platform/network/margen/ResourceError.h
    platform/network/margen/ResourceRequest.h
    platform/network/margen/ResourceResponse.h
)
