// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

//! `!#if` / `!#else` / `!#endif` of uBlock-style lists, which the engine itself
//! would read as comments and so apply the rules of every branch.

/// What this browser is, in the words of the lists.
fn known(token: &str) -> bool {
    matches!(token, "true" | "ext_ublock" | "env_chromium" | "cap_user_stylesheet" | "adguard_ext_chromium")
}

fn holds(expression: &str) -> bool {
    expression.split("||").any(|any| {
        any.split("&&").all(|token| {
            let token = token.trim_matches([' ', '(', ')']);
            match token.strip_prefix('!') {
                Some(not) => !known(not.trim()),
                None => known(token),
            }
        })
    })
}

pub fn run(list: &str) -> String {
    if !list.contains("!#if") {
        return list.to_owned();
    }
    let mut out = String::with_capacity(list.len());
    let mut branches: Vec<bool> = vec![];
    for line in list.lines() {
        if let Some(e) = line.strip_prefix("!#if") {
            branches.push(holds(e.trim()));
        } else if line.starts_with("!#else") {
            if let Some(last) = branches.last_mut() {
                *last = !*last;
            }
        } else if line.starts_with("!#endif") {
            branches.pop();
        } else if branches.iter().all(|b| *b) {
            out.push_str(line);
            out.push('\n');
        }
    }
    out
}

#[cfg(test)]
mod tests {
    #[test]
    fn keeps_only_our_branches() {
        let list = "a\n!#if env_firefox\nb\n!#else\nc\n!#endif\n!#if env_chromium && !env_mobile\nd\n!#if cap_html_filtering\ne\n!#endif\nf\n!#endif\ng";
        assert_eq!(super::run(list), "a\nc\nd\nf\ng\n");
    }
}
