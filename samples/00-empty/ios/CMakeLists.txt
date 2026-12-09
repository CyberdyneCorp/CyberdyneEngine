# samples/00-empty/ios — the empty project, as an iOS application bundle. M11.e's risk spike.
#
# The question this target answers is whether a hosted runner can produce a mobile artefact at
# all, so it carries as little as an application can: the runtime, the iOS platform port and the
# UIKit lifecycle around them. It draws nothing and needs no Metal device, which keeps the answer
# about the toolchain, the build system and the packaging rather than about a GPU a runner may not
# have. `just package-ios` builds and packages it; `just package-ios-test` launches it on a
# simulator and reads the report it prints.

set(CY_IOS_EMPTY_BUNDLE_IDENTIFIER "com.cyberdyne.engine.empty" CACHE STRING
    "Bundle identifier for the empty iOS application")

cy_add_module(
    NAME cy_sample_empty_ios
    LAYER tools
    TYPE EXECUTABLE
    SOURCES main.mm
    PRIVATE_DEPENDENCIES
        cy::runtime cy::platform-ios
        "-framework UIKit" "-framework QuartzCore")
set_source_files_properties(main.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")

# Unsigned: a hosted runner has no Apple identity, and an unsigned device bundle is what a
# distributor re-signs. The simulator accepts the linker's ad-hoc signature.
set_target_properties(cy_sample_empty_ios PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${CY_IOS_EMPTY_BUNDLE_IDENTIFIER}"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME ""
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED "NO")
