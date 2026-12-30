// SPDX-License-Identifier: MIT
//! The files a glTF names beside itself: its buffers and its images.
//!
//! An external `.gltf` is copied into the project before it is imported, and these are copied with
//! it ([`crate::assets`]). Only what stands under the model's own folder is: a path that leaves it,
//! and a link that leads out of it, is left behind for the importer to name.

use std::path::{Path, PathBuf};

use cy_editor_core::{Problem, Result};
use cy_editor_json::Json;

/// `GLTF_CHUNK_JSON`, and where a `.glb`'s first chunk begins.
const JSON_CHUNK: &[u8] = b"JSON";
const FIRST_CHUNK: usize = 12;

/// The paths `source` names, relative to it. A document that cannot be read names none: the
/// importer says what is wrong with it.
pub(crate) fn gltf_companions(source: &Path) -> Result<Vec<PathBuf>> {
    let bytes = std::fs::read(source)
        .map_err(|error| Problem::new(format!("read {}", source.display()), error.to_string()))?;
    let Some(folder) = source
        .parent()
        .and_then(|folder| folder.canonicalize().ok())
    else {
        return Ok(Vec::new());
    };
    let document = std::str::from_utf8(json_of(&bytes))
        .ok()
        .and_then(|text| cy_editor_json::parse(text).ok())
        .unwrap_or(Json::Null);
    Ok(["buffers", "images"]
        .into_iter()
        .flat_map(|list| match document.get(list) {
            Json::Array(entries) => entries.as_slice(),
            _ => &[],
        })
        .filter_map(|entry| entry.get("uri").as_text())
        .filter_map(relative_path)
        .filter(|path| {
            folder
                .join(path)
                .canonicalize()
                .is_ok_and(|real| real.starts_with(&folder))
        })
        .collect())
}

/// The JSON of a `.glb`, and a `.gltf` as it is.
fn json_of(bytes: &[u8]) -> &[u8] {
    if !bytes.starts_with(b"glTF") {
        return bytes;
    }
    let chunk = bytes.get(FIRST_CHUNK..).unwrap_or_default();
    match (chunk.first_chunk::<4>(), chunk.get(4..8)) {
        (Some(length), Some(JSON_CHUNK)) => usize::try_from(u32::from_le_bytes(*length))
            .ok()
            .and_then(|length| chunk.get(8..)?.get(..length))
            .unwrap_or_default(),
        _ => &[],
    }
}

/// The file a URI names, its percent escapes undone. None for a `data:` URI, or any other with a
/// scheme, and for an absolute path.
fn relative_path(uri: &str) -> Option<PathBuf> {
    let path = percent_decoded(uri)?;
    let scheme = path
        .split('/')
        .next()
        .is_some_and(|first| first.contains(':'));
    (!scheme && !path.starts_with(['/', '\\']) && !path.is_empty()).then(|| PathBuf::from(path))
}

fn percent_decoded(uri: &str) -> Option<String> {
    let mut decoded = Vec::with_capacity(uri.len());
    let mut rest = uri.as_bytes();
    while let Some((&byte, after)) = rest.split_first() {
        if byte == b'%' {
            let digits = std::str::from_utf8(after.get(..2)?).ok()?;
            decoded.push(u8::from_str_radix(digits, 16).ok()?);
            rest = &after[2..];
        } else {
            decoded.push(byte);
            rest = after;
        }
    }
    String::from_utf8(decoded).ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    const DOCUMENT: &str = r#"{"buffers":[{"uri":"chair.bin"},{"byteLength":4}],
        "images":[{"uri":"textures/old%20oak.png"},{"uri":"data:image/png;base64,AAAA"},
                  {"uri":"../secret.png"},{"uri":"/etc/passwd"},{"uri":"https://a.b/c.png"},
                  {"bufferView":0},{"uri":"missing.png"},{"uri":"bad%2"}]}"#;

    fn folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("cy-gltf-{name}-{}", std::process::id()));
        std::fs::remove_dir_all(&folder).ok();
        std::fs::create_dir_all(folder.join("model/textures")).unwrap();
        std::fs::write(folder.join("secret.png"), b"secret").unwrap();
        std::fs::write(folder.join("model/chair.bin"), b"bin").unwrap();
        std::fs::write(folder.join("model/textures/old oak.png"), b"png").unwrap();
        folder
    }

    #[test]
    fn a_gltf_names_its_buffers_and_images_and_nothing_outside_its_folder() {
        let folder = folder("text");
        let source = folder.join("model/chair.gltf");
        std::fs::write(&source, DOCUMENT).unwrap();
        let expected = vec![
            PathBuf::from("chair.bin"),
            PathBuf::from("textures/old oak.png"),
        ];
        assert_eq!(gltf_companions(&source).unwrap(), expected);

        let mut binary = b"glTF\x02\0\0\0\0\0\0\0".to_vec();
        binary.extend(u32::try_from(DOCUMENT.len()).unwrap().to_le_bytes());
        binary.extend(b"JSON");
        binary.extend(DOCUMENT.as_bytes());
        binary.extend(b"\x04\0\0\0BIN\0\0\0\0\0");
        let source = folder.join("model/chair.glb");
        std::fs::write(&source, &binary).unwrap();
        assert_eq!(gltf_companions(&source).unwrap(), expected);

        for broken in [
            &binary[..14],
            &binary[..60],
            b"glTF",
            b"{\"images\":",
            b"\xFF",
        ] {
            std::fs::write(&source, broken).unwrap();
            assert!(gltf_companions(&source).unwrap().is_empty());
        }
        std::fs::remove_dir_all(folder).ok();
    }

    #[cfg(unix)]
    #[test]
    fn a_link_out_of_the_models_folder_is_left_behind() {
        let folder = folder("link");
        let source = folder.join("model/chair.gltf");
        std::fs::write(&source, r#"{"images":[{"uri":"oak.png"}]}"#).unwrap();
        std::os::unix::fs::symlink("../secret.png", folder.join("model/oak.png")).unwrap();
        assert!(gltf_companions(&source).unwrap().is_empty());
        std::fs::remove_dir_all(folder).ok();
    }
}
