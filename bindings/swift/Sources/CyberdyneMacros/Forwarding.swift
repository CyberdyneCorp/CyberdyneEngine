// SPDX-License-Identifier: MIT
// Forwarding.swift — the macro types the compiler asks this plugin for.
//
// `#externalMacro(module: "CyberdyneMacros", type: "BehaviourMacro")` names a module and a type, and
// the plugin resolves the pair by comparing it with `String(reflecting:)` of each type it provides.
// So the types the compiler asks for have to be declared in THIS module, while the expansions live
// in `CyberdyneMacroExpansions` (Plugin.swift says why). Each type here hands its arguments to the
// expansion of the same name, unchanged.

import CyberdyneMacroExpansions
import SwiftSyntax
import SwiftSyntaxMacros

/// `@Behaviour`, served by `CyberdyneMacroExpansions.BehaviourMacro`.
public enum BehaviourMacro: MemberMacro, ExtensionMacro {
    /// The members `@Behaviour` adds to the class.
    public static func expansion(
        of node: AttributeSyntax,
        providingMembersOf declaration: some DeclGroupSyntax,
        conformingTo protocols: [TypeSyntax],
        in context: some MacroExpansionContext
    ) throws -> [DeclSyntax] {
        try CyberdyneMacroExpansions.BehaviourMacro.expansion(
            of: node, providingMembersOf: declaration, conformingTo: protocols, in: context)
    }

    /// The conformance `@Behaviour` adds to the class.
    public static func expansion(
        of node: AttributeSyntax,
        attachedTo declaration: some DeclGroupSyntax,
        providingExtensionsOf type: some TypeSyntaxProtocol,
        conformingTo protocols: [TypeSyntax],
        in context: some MacroExpansionContext
    ) throws -> [ExtensionDeclSyntax] {
        try CyberdyneMacroExpansions.BehaviourMacro.expansion(
            of: node, attachedTo: declaration, providingExtensionsOf: type,
            conformingTo: protocols, in: context)
    }
}

/// `@Component`, served by `CyberdyneMacroExpansions.ComponentMacro`.
public enum ComponentMacro: MemberMacro, ExtensionMacro {
    /// The members `@Component` adds to the struct.
    public static func expansion(
        of node: AttributeSyntax,
        providingMembersOf declaration: some DeclGroupSyntax,
        conformingTo protocols: [TypeSyntax],
        in context: some MacroExpansionContext
    ) throws -> [DeclSyntax] {
        try CyberdyneMacroExpansions.ComponentMacro.expansion(
            of: node, providingMembersOf: declaration, conformingTo: protocols, in: context)
    }

    /// The conformance `@Component` adds to the struct.
    public static func expansion(
        of node: AttributeSyntax,
        attachedTo declaration: some DeclGroupSyntax,
        providingExtensionsOf type: some TypeSyntaxProtocol,
        conformingTo protocols: [TypeSyntax],
        in context: some MacroExpansionContext
    ) throws -> [ExtensionDeclSyntax] {
        try CyberdyneMacroExpansions.ComponentMacro.expansion(
            of: node, attachedTo: declaration, providingExtensionsOf: type,
            conformingTo: protocols, in: context)
    }
}

/// `@System`, served by `CyberdyneMacroExpansions.SystemMacro`.
public enum SystemMacro: PeerMacro {
    /// The registration peer `@System` emits beside the function.
    public static func expansion(
        of node: AttributeSyntax,
        providingPeersOf declaration: some DeclSyntaxProtocol,
        in context: some MacroExpansionContext
    ) throws -> [DeclSyntax] {
        try CyberdyneMacroExpansions.SystemMacro.expansion(
            of: node, providingPeersOf: declaration, in: context)
    }
}

/// `@GameModule`, served by `CyberdyneMacroExpansions.GameModuleMacro`.
public enum GameModuleMacro: PeerMacro {
    /// The module entry point `@GameModule` emits beside the type.
    public static func expansion(
        of node: AttributeSyntax,
        providingPeersOf declaration: some DeclSyntaxProtocol,
        in context: some MacroExpansionContext
    ) throws -> [DeclSyntax] {
        try CyberdyneMacroExpansions.GameModuleMacro.expansion(
            of: node, providingPeersOf: declaration, in: context)
    }
}
