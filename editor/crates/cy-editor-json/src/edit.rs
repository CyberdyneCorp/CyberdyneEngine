// SPDX-License-Identifier: MIT
//! One text member of a JSON file changed, and every other byte left as its author wrote it.
//!
//! A manifest a person keeps in version control is not parsed and written back: that would sort its
//! members and lay it out again, and the diff would show the whole file for one name.

use cy_editor_core::problem::Result;

use crate::{Json, Parser, refuse};

/// Where one member of an object is, in bytes.
struct Member {
    key: String,
    key_at: usize,
    value_at: usize,
    end: usize,
}

/// `text` with the member `key` of the object at `path` set to `value`, or removed for `None`.
///
/// A new member goes first, laid out as the member it goes before. Removing one that is not there
/// changes nothing. Of two members with one key the last counts, as it does when the file is read.
///
/// # Errors
///
/// When `text` is not JSON, or there is no object at `path`.
pub fn with_text_member(
    text: &str,
    path: &[&str],
    key: &str,
    value: Option<&str>,
) -> Result<String> {
    crate::parse(text)?;
    let mut parser = Parser {
        rest: text.as_bytes(),
        at: 0,
    };
    let (mut open, mut members) = members_of(&mut parser)?;
    for step in path {
        parser.at = members
            .iter()
            .rfind(|member| member.key == *step)
            .ok_or_else(|| refuse(format!("change {key}"), format!("there is no {step:?}")))?
            .value_at;
        (open, members) = members_of(&mut parser)?;
    }
    let found = members.iter().rposition(|member| member.key == key);
    let edited = match (value, found) {
        (None, None) => text.to_string(),
        (None, Some(index)) => {
            let (from, until) = removed(&members, index);
            format!("{}{}", &text[..from], &text[until..])
        }
        (Some(value), Some(index)) => format!(
            "{}{}{}",
            &text[..members[index].value_at],
            Json::text(value).render(),
            &text[members[index].end..]
        ),
        (Some(value), None) => {
            let pair = format!(
                "{}: {}",
                Json::text(key).render(),
                Json::text(value).render()
            );
            let blank = members
                .first()
                .map_or("", |first| &text[open..first.key_at]);
            let comma = if members.is_empty() { "" } else { "," };
            format!("{}{blank}{pair}{comma}{}", &text[..open], &text[open..])
        }
    };
    Ok(edited)
}

/// The object `parser` is at: where its inside starts, and its members in the order written.
fn members_of(parser: &mut Parser<'_>) -> Result<(usize, Vec<Member>)> {
    parser.spaces();
    parser.expect("{")?;
    let open = parser.at;
    let mut members = Vec::new();
    parser.spaces();
    while parser.peek() != Some(b'}') {
        let key_at = parser.at;
        let key = parser.string()?;
        parser.spaces();
        parser.expect(":")?;
        parser.spaces();
        let value_at = parser.at;
        parser.value(0)?;
        members.push(Member {
            key,
            key_at,
            value_at,
            end: parser.at,
        });
        parser.spaces();
        if parser.peek() == Some(b',') {
            parser.at += 1;
            parser.spaces();
        }
    }
    Ok((open, members))
}

/// The bytes that go with a member: up to the next one, or from the end of the one before it.
fn removed(members: &[Member], index: usize) -> (usize, usize) {
    match (members.get(index + 1), index.checked_sub(1)) {
        (Some(next), _) => (members[index].key_at, next.key_at),
        (None, Some(before)) => (members[before].end, members[index].end),
        (None, None) => (members[index].key_at, members[index].end),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const MANIFEST: &str = "{\n  \"name\": \"Yard\",\n  \"engine\": \"CyberEngine\",\n  \
                            \"project\": { \"version\": \"1.0.0\" }\n}\n";

    fn edited(path: &[&str], key: &str, value: Option<&str>) -> String {
        with_text_member(MANIFEST, path, key, value).unwrap()
    }

    #[test]
    fn only_the_member_changes() {
        assert_eq!(
            edited(&[], "name", Some("My \"Game\"")),
            MANIFEST.replace("\"Yard\"", "\"My \\\"Game\\\"\"")
        );
        assert_eq!(
            edited(&["project"], "version", Some("1.1.0")),
            MANIFEST.replace("1.0.0", "1.1.0")
        );
    }

    #[test]
    fn a_new_member_is_laid_out_as_its_neighbours() {
        assert_eq!(
            edited(&[], "icon", Some("icon.png")),
            MANIFEST.replacen("{\n", "{\n  \"icon\": \"icon.png\",\n", 1)
        );
        assert_eq!(
            edited(&["project"], "name", Some("Yard")),
            MANIFEST.replace("{ \"version", "{ \"name\": \"Yard\", \"version")
        );
        assert_eq!(
            with_text_member("{}", &[], "name", Some("Yard")).unwrap(),
            "{\"name\": \"Yard\"}"
        );
    }

    #[test]
    fn a_removed_member_takes_its_comma_with_it() {
        assert_eq!(
            edited(&[], "name", None),
            MANIFEST.replace("\"name\": \"Yard\",\n  ", "")
        );
        assert_eq!(
            edited(&["project"], "version", None)
                .matches("{  }")
                .count(),
            1
        );
        let last = "{\"a\": 1, \"name\": \"Yard\"}";
        assert_eq!(
            with_text_member(last, &[], "name", None).unwrap(),
            "{\"a\": 1}"
        );
        assert_eq!(edited(&[], "icon", None), MANIFEST);
    }

    #[test]
    fn what_is_not_an_object_is_refused() {
        for text in ["[]", "{", "", "{} {}"] {
            assert!(
                with_text_member(text, &[], "name", Some("Yard")).is_err(),
                "{text}"
            );
        }
        assert!(with_text_member(MANIFEST, &["name"], "x", Some("y")).is_err());
        assert!(with_text_member(MANIFEST, &["none"], "x", Some("y")).is_err());
    }
}
