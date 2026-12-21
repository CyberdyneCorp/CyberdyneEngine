// Plugin.swift — the compiler plugin this target is.
//
// A macro implementation is a program the Swift compiler launches and talks to over a pipe. This
// file is its `main`. The macros themselves are in the `CyberdyneMacroExpansions` library, and
// Forwarding.swift gives each one the name the compiler asks for. The split is what lets
// `CyberdyneMacrosTests` link the macros on Windows. A test bundle that depends on this executable target links its objects, and
// SwiftPM 6.0 on Windows does not rename a macro target's `main`, so the bundle's runner and this
// `@main` collide at link time.

import CyberdyneMacroExpansions
import SwiftCompilerPlugin
import SwiftSyntaxMacros

@main
struct CyberdyneMacrosPlugin: CompilerPlugin {
    let providingMacros: [Macro.Type] = [
        BehaviourMacro.self,
        ComponentMacro.self,
        SystemMacro.self,
        GameModuleMacro.self,
    ]
}
