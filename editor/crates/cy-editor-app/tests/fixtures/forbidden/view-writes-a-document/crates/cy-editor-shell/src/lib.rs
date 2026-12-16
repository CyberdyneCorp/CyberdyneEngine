// SPDX-License-Identifier: MIT
//! A panel that renames an entity by writing the document itself.
#![forbid(unsafe_code)]

pub fn rename_clicked(panels: &mut Panels<'_>, node: NodeId, name: &str) {
    let actor = panels.editor.actor();
    let _ = panels
        .document()
        .with_transaction("Rename", actor, |document| document.set_name(node, name));
}
