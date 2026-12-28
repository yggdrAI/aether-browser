// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

//! C ABI around Brave's `adblock` engine.
//!
//! Rules of the interface:
//! * Every pointer returned from here is released by the matching `*_free`.
//! * Strings are UTF-8 and passed as pointer plus length, never NUL-scanned.
//! * No panic crosses the boundary: a failure means "no match" or a null pointer.
//! * Lists never bring code. They may call the fixed functions in
//!   `scriptlets.js`, those marked "trusted" only from trusted text.

mod preprocess;

use std::collections::HashSet;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::{ptr, slice, str};

use adblock::lists::{parse_filter, read_list_metadata, FilterSet, ParseOptions, ParsedLine};
use adblock::request::Request;
use adblock::resources::{MimeType, PermissionMask, Resource, ResourceType};
use adblock::cosmetic_filter_cache::ProceduralOrActionFilter;
use adblock::Engine;
use serde_json::{json, Value};

pub const VERDICT_BLOCK: u32 = 1;
pub const VERDICT_EXCEPTION: u32 = 2;
pub const VERDICT_IMPORTANT: u32 = 4;

pub const RULE_INVALID: u32 = 0;
pub const RULE_NETWORK: u32 = 1;
pub const RULE_COSMETIC: u32 = 2;
pub const RULE_IGNORED: u32 = 3;

pub struct AetherFilter {
    engine: Engine,
}

/// Bytes owned by Rust. Release with [`aether_bytes_free`].
#[repr(C)]
pub struct AetherBytes {
    data: *mut u8,
    len: usize,
}

impl AetherBytes {
    fn empty() -> Self {
        Self { data: ptr::null_mut(), len: 0 }
    }

    fn from_vec(bytes: Vec<u8>) -> Self {
        if bytes.is_empty() {
            return Self::empty();
        }
        let boxed = bytes.into_boxed_slice();
        let len = boxed.len();
        Self { data: Box::into_raw(boxed) as *mut u8, len }
    }
}

unsafe fn bytes<'a>(data: *const u8, len: usize) -> &'a [u8] {
    if data.is_null() || len == 0 {
        &[]
    } else {
        slice::from_raw_parts(data, len)
    }
}

unsafe fn text<'a>(data: *const u8, len: usize) -> &'a str {
    str::from_utf8(bytes(data, len)).unwrap_or("")
}

/// Rules carry the permissions of their list; a function marked "trusted"
/// runs only for rules that have this one.
const MAY_CALL: PermissionMask = PermissionMask::from_bits(1);
const TRUSTED: PermissionMask = PermissionMask::from_bits(2);

fn scriptlets() -> Vec<Resource> {
    use base64::{prelude::BASE64_STANDARD, Engine as _};
    include_str!("scriptlets.js")
        .split("\n/// ")
        .skip(1)
        .filter_map(|section| {
            let (head, code) = section.split_once('\n')?;
            let mut names: Vec<String> = head.split_whitespace().map(str::to_owned).collect();
            let trusted = names.last().is_some_and(|n| n == "trusted");
            if trusted {
                names.pop();
            }
            let file = |n: String| if n.contains(".js") { n } else { n + ".js" };
            let mut names = names.into_iter().map(file);
            let name = names.next()?;
            let mut dependencies = vec![];
            for (call, dependency) in
                [("aetherLib()", "aether-lib.js"), ("aetherTimer(", "aether-timer.js"), ("aetherStore(", "aether-store.js")]
            {
                if name != dependency && code.contains(call) {
                    dependencies.push(dependency.to_owned());
                }
            }
            Some(Resource {
                name,
                aliases: names.collect(),
                kind: ResourceType::Mime(MimeType::ApplicationJavascript),
                content: BASE64_STANDARD.encode(code.trim()),
                dependencies,
                permission: if trusted { MAY_CALL | TRUSTED } else { MAY_CALL },
            })
        })
        .collect()
}

fn ready(mut engine: Engine) -> *mut AetherFilter {
    engine.use_resources(scriptlets());
    Box::into_raw(Box::new(AetherFilter { engine }))
}

/// Compiles filter lists. Lines that cannot be parsed are skipped. Rules in
/// `trusted` may call all scriptlets, those in `builtin` the harmless ones,
/// those in `data` none.
///
/// # Safety
/// The pointers must be valid for their lengths.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_new(
    data: *const u8, len: usize,
    builtin: *const u8, builtin_len: usize,
    trusted: *const u8, trusted_len: usize,
) -> *mut AetherFilter {
    let parts = [
        (bytes(data, len), PermissionMask::default()),
        (bytes(builtin, builtin_len), MAY_CALL),
        (bytes(trusted, trusted_len), MAY_CALL | TRUSTED),
    ];
    catch_unwind(AssertUnwindSafe(|| {
        let mut set = FilterSet::new(false);
        for (raw, permissions) in parts {
            let list = preprocess::run(&String::from_utf8_lossy(raw));
            set.add_filter_list(list, ParseOptions { permissions, ..Default::default() });
        }
        ready(Engine::new_with_filter_set(set))
    }))
    .unwrap_or(ptr::null_mut())
}

/// Loads an engine written by [`aether_filter_serialize`]; null if it is
/// damaged or was written by an incompatible version.
///
/// # Safety
/// `data` must point to `len` readable bytes.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_deserialize(data: *const u8, len: usize) -> *mut AetherFilter {
    let raw = bytes(data, len);
    catch_unwind(AssertUnwindSafe(|| {
        let mut engine = Engine::default();
        match engine.deserialize(raw) {
            Ok(()) => ready(engine),
            Err(_) => ptr::null_mut(),
        }
    }))
    .unwrap_or(ptr::null_mut())
}

/// # Safety
/// `filter` must be a live engine or null.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_serialize(filter: *const AetherFilter) -> AetherBytes {
    let Some(filter) = filter.as_ref() else { return AetherBytes::empty() };
    catch_unwind(AssertUnwindSafe(|| AetherBytes::from_vec(filter.engine.serialize())))
        .unwrap_or_else(|_| AetherBytes::empty())
}

/// # Safety
/// `filter` must come from this library and must not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_free(filter: *mut AetherFilter) {
    if !filter.is_null() {
        drop(Box::from_raw(filter));
    }
}

/// # Safety
/// `value` must come from this library and must not be used afterwards.
#[no_mangle]
pub unsafe extern "C" fn aether_bytes_free(value: AetherBytes) {
    if !value.data.is_null() {
        drop(Box::from_raw(ptr::slice_from_raw_parts_mut(value.data, value.len)));
    }
}

/// Checks one request and returns a set of `VERDICT_*` flags. Exceptions are
/// normally only looked for after a blocking match; `report_exceptions` looks
/// always, so that one engine can exempt a request from the others.
/// If a rule removes parameters from the address, `rewritten` (may be null)
/// receives the new one.
///
/// # Safety
/// All pointers must be valid for their lengths; `filter` live or null.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_check(
    filter: *const AetherFilter,
    url: *const u8, url_len: usize,
    source: *const u8, source_len: usize,
    kind: *const u8, kind_len: usize,
    method: *const u8, method_len: usize,
    report_exceptions: bool,
    rewritten: *mut AetherBytes,
) -> u32 {
    let Some(filter) = filter.as_ref() else { return 0 };
    let (url, source) = (text(url, url_len), text(source, source_len));
    let (kind, method) = (text(kind, kind_len), text(method, method_len));
    catch_unwind(AssertUnwindSafe(|| {
        let Ok(request) = Request::new(url, source, kind, method) else { return 0 };
        let result = filter.engine.check_network_request_subset(&request, false, report_exceptions);
        let mut flags = 0;
        if result.should_block() {
            flags |= VERDICT_BLOCK;
        }
        if result.exception.is_some() {
            flags |= VERDICT_EXCEPTION;
        }
        if result.important {
            flags |= VERDICT_IMPORTANT;
        }
        if let (Some(out), Some(clean)) = (rewritten.as_mut(), result.rewritten_url) {
            *out = AetherBytes::from_vec(clean.into_bytes());
        }
        flags
    }))
    .unwrap_or(0)
}

/// Cosmetic rules for a page as JSON:
/// `{"hide":[..],"styles":[[selector,style]..],"exceptions":[..],"generichide":bool,"script":string}`.
///
/// # Safety
/// `url` must be valid for `url_len` bytes; `filter` live or null.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_cosmetics(
    filter: *const AetherFilter,
    url: *const u8, url_len: usize,
) -> AetherBytes {
    let Some(filter) = filter.as_ref() else { return AetherBytes::empty() };
    let url = text(url, url_len);
    catch_unwind(AssertUnwindSafe(|| {
        let found = filter.engine.url_cosmetic_resources(url);
        let styles: Vec<_> = found
            .procedural_actions
            .iter()
            .filter_map(|a| serde_json::from_str::<ProceduralOrActionFilter>(a).ok()?.as_css())
            .collect();
        let value = json!({
            "hide": found.hide_selectors,
            "styles": styles,
            "script": found.injected_script,
            "exceptions": found.exceptions,
            "generichide": found.generichide,
        });
        AetherBytes::from_vec(value.to_string().into_bytes())
    }))
    .unwrap_or_else(|_| AetherBytes::empty())
}

/// Generic selectors for the classes and ids found on a page. Takes
/// `{"classes":[..],"ids":[..],"exceptions":[..]}`, returns a JSON array.
///
/// # Safety
/// `query` must be valid for `query_len` bytes; `filter` live or null.
#[no_mangle]
pub unsafe extern "C" fn aether_filter_generic_selectors(
    filter: *const AetherFilter,
    query: *const u8, query_len: usize,
) -> AetherBytes {
    let Some(filter) = filter.as_ref() else { return AetherBytes::empty() };
    let query = bytes(query, query_len);
    catch_unwind(AssertUnwindSafe(|| {
        let query: Value = serde_json::from_slice(query).unwrap_or(Value::Null);
        let strings = |key: &str| -> Vec<String> {
            query[key]
                .as_array()
                .map(|a| a.iter().filter_map(|v| v.as_str().map(str::to_owned)).collect())
                .unwrap_or_default()
        };
        let exceptions: HashSet<String> = strings("exceptions").into_iter().collect();
        let found =
            filter.engine.hidden_class_id_selectors(strings("classes"), strings("ids"), &exceptions);
        AetherBytes::from_vec(json!(found).to_string().into_bytes())
    }))
    .unwrap_or_else(|_| AetherBytes::empty())
}

/// The registrable domain of a host (`a.b.co.uk` -> `b.co.uk`), using the
/// public suffix list. Empty if there is none, for example for an IP address.
///
/// # Safety
/// `host` must be valid for `host_len` bytes.
#[no_mangle]
pub unsafe extern "C" fn aether_registrable_domain(host: *const u8, host_len: usize) -> AetherBytes {
    let host = text(host, host_len);
    catch_unwind(AssertUnwindSafe(|| {
        if host.parse::<std::net::IpAddr>().is_ok() || !host.contains('.') {
            return AetherBytes::empty();
        }
        match adblock::url_parser::parse_url(&format!("https://{host}/")) {
            Some(url) => AetherBytes::from_vec(url.domain().as_bytes().to_vec()),
            None => AetherBytes::empty(),
        }
    }))
    .unwrap_or_else(|_| AetherBytes::empty())
}

/// Classifies a single rule as one of the `RULE_*` values.
///
/// # Safety
/// `rule` must be valid for `rule_len` bytes.
#[no_mangle]
pub unsafe extern "C" fn aether_rule_kind(rule: *const u8, rule_len: usize) -> u32 {
    let rule = text(rule, rule_len);
    catch_unwind(AssertUnwindSafe(|| rule_kind(rule))).unwrap_or(RULE_INVALID)
}

fn rule_kind(rule: &str) -> u32 {
    use adblock::lists::FilterParseError as E;
    match parse_filter(rule, false, ParseOptions::default()) {
        Ok(ParsedLine::Network(_)) => RULE_NETWORK,
        Ok(ParsedLine::Cosmetic(_)) => RULE_COSMETIC,
        Err(E::Comment | E::Empty) => RULE_IGNORED,
        Err(_) => RULE_INVALID,
    }
}

/// Counts the rules of a list and reads its title, as JSON:
/// `{"title":string|null,"network":n,"cosmetic":n,"invalid":n}`.
///
/// # Safety
/// `data` must be valid for `len` bytes.
#[no_mangle]
pub unsafe extern "C" fn aether_list_summary(data: *const u8, len: usize) -> AetherBytes {
    let list = String::from_utf8_lossy(bytes(data, len));
    catch_unwind(AssertUnwindSafe(|| {
        let mut counts = [0u32; 4];
        for line in list.lines() {
            counts[rule_kind(line) as usize] += 1;
        }
        let value = json!({
            "title": read_list_metadata(&list).title,
            "network": counts[RULE_NETWORK as usize],
            "cosmetic": counts[RULE_COSMETIC as usize],
            "invalid": counts[RULE_INVALID as usize],
        });
        AetherBytes::from_vec(value.to_string().into_bytes())
    }))
    .unwrap_or_else(|_| AetherBytes::empty())
}

#[cfg(test)]
mod tests {
    use super::*;

    const LIST: &str = "! Title: Test list\n||ads.example^$third-party\n@@||ads.example/ok.js\n\
        /banner/*$image\n||evil.example^$important\nsite.example##.promo\n##.generic-ad\n\
        site.example##+js(set, a, 1)\n";

    struct Handle(*mut AetherFilter);
    impl Drop for Handle {
        fn drop(&mut self) {
            unsafe { aether_filter_free(self.0) }
        }
    }

    fn compile(plain: &str, builtin: &str, trusted: &str) -> Handle {
        Handle(unsafe {
            aether_filter_new(
                plain.as_ptr(), plain.len(), builtin.as_ptr(), builtin.len(), trusted.as_ptr(), trusted.len(),
            )
        })
    }

    fn engine() -> Handle {
        compile(LIST, "", "")
    }

    fn check(f: &Handle, url: &str, source: &str, kind: &str) -> u32 {
        unsafe {
            aether_filter_check(
                f.0, url.as_ptr(), url.len(), source.as_ptr(), source.len(),
                kind.as_ptr(), kind.len(), b"get".as_ptr(), 3, false, ptr::null_mut(),
            )
        }
    }

    fn take(b: AetherBytes) -> Value {
        let v = serde_json::from_slice(unsafe { bytes(b.data, b.len) }).unwrap();
        unsafe { aether_bytes_free(b) };
        v
    }

    #[test]
    fn blocks_third_party_and_honours_exceptions() {
        let f = engine();
        let page = "https://news.example/";
        assert_eq!(check(&f, "https://ads.example/a.js", page, "script"), VERDICT_BLOCK);
        assert_eq!(check(&f, "https://ads.example/a.js", "https://ads.example/", "script"), 0);
        assert_eq!(check(&f, "https://ads.example/ok.js", page, "script"), VERDICT_EXCEPTION);
        assert_eq!(check(&f, "https://news.example/banner/1.png", page, "image"), VERDICT_BLOCK);
        assert_eq!(check(&f, "https://news.example/banner/1.js", page, "script"), 0);
        assert_eq!(
            check(&f, "https://evil.example/", page, "script"),
            VERDICT_BLOCK | VERDICT_IMPORTANT
        );
    }

    #[test]
    fn cosmetic_rules_and_no_scriptlets() {
        let f = engine();
        let url = "https://site.example/x";
        let v = take(unsafe { aether_filter_cosmetics(f.0, url.as_ptr(), url.len()) });
        assert_eq!(v["hide"], json!([".promo"]));
        assert_eq!(v["script"], ""); // an added list may not call anything
        let q = r#"{"classes":["generic-ad","other"],"ids":[],"exceptions":[]}"#;
        let v = take(unsafe { aether_filter_generic_selectors(f.0, q.as_ptr(), q.len()) });
        assert_eq!(v, json!([".generic-ad"]));
    }

    #[test]
    fn scriptlets_follow_the_trust_in_a_list() {
        let rules = "s.example##+js(set, a.b, false)\ns.example##+js(trusted-rpfr, x, y)\ns.example##+js(rpnt, script, a, b)";
        let script = |f: &Handle| {
            let url = "https://s.example/";
            let v = take(unsafe { aether_filter_cosmetics(f.0, url.as_ptr(), url.len()) });
            v["script"].as_str().unwrap().to_owned()
        };
        assert_eq!(script(&compile(rules, "", "")), "");
        let some = script(&compile("", rules, ""));
        assert!(some.contains("setConstant(\"a.b\", \"false\")") && some.contains("function aetherLib"));
        assert!(!some.contains("replaceFetch(\""));
        let all = compile("", "", rules);
        assert!(script(&all).contains("replaceFetch(\"x\", \"y\")"));
        // The permissions survive the cache.
        let b = unsafe { aether_filter_serialize(all.0) };
        let again = Handle(unsafe { aether_filter_deserialize(b.data, b.len) });
        unsafe { aether_bytes_free(b) };
        assert!(script(&again).contains("replaceFetch(\"x\", \"y\")"));
    }

    #[test]
    fn removes_parameters() {
        let f = compile("*$removeparam=utm_source", "", "");
        let (url, page) = ("https://a.example/?q=1&utm_source=x", "https://a.example/");
        let mut out = AetherBytes::empty();
        let v = unsafe {
            aether_filter_check(
                f.0, url.as_ptr(), url.len(), page.as_ptr(), page.len(),
                b"document".as_ptr(), 8, b"get".as_ptr(), 3, false, &mut out,
            )
        };
        assert_eq!(v, 0);
        assert_eq!(unsafe { bytes(out.data, out.len) }, b"https://a.example/?q=1");
        unsafe { aether_bytes_free(out) };
    }

    #[test]
    fn survives_a_round_trip_and_rejects_garbage() {
        let f = engine();
        let b = unsafe { aether_filter_serialize(f.0) };
        let again = Handle(unsafe { aether_filter_deserialize(b.data, b.len) });
        unsafe { aether_bytes_free(b) };
        assert!(!again.0.is_null());
        let page = "https://news.example/";
        assert_eq!(check(&again, "https://ads.example/a.js", page, "script"), VERDICT_BLOCK);
        assert!(unsafe { aether_filter_deserialize(b"garbage".as_ptr(), 7) }.is_null());
    }

    #[test]
    fn bad_input_is_harmless() {
        let none = Handle(ptr::null_mut());
        assert_eq!(check(&none, "https://a.example/", "", "script"), 0);
        let f = engine();
        assert_eq!(check(&f, "not a url", "also not", "nonsense"), 0);
        assert_eq!(unsafe { aether_rule_kind(ptr::null(), 0) }, RULE_IGNORED);
    }

    #[test]
    fn registrable_domains() {
        let domain = |h: &str| unsafe {
            let b = aether_registrable_domain(h.as_ptr(), h.len());
            let s = String::from_utf8(bytes(b.data, b.len).to_vec()).unwrap();
            aether_bytes_free(b);
            s
        };
        assert_eq!(domain("www.shop.example.co.uk"), "example.co.uk");
        assert_eq!(domain("example.com"), "example.com");
        assert_eq!(domain("127.0.0.1"), "");
        assert_eq!(domain("localhost"), "");
    }

    #[test]
    fn classifies_and_counts_rules() {
        assert_eq!(rule_kind("||a.example^"), RULE_NETWORK);
        assert_eq!(rule_kind("a.example##.x"), RULE_COSMETIC);
        assert_eq!(rule_kind("! note"), RULE_IGNORED);
        assert_eq!(rule_kind("||a.example^$nonsenseoption"), RULE_INVALID);
        let v = take(unsafe { aether_list_summary(LIST.as_ptr(), LIST.len()) });
        assert_eq!(v["title"], "Test list");
        assert_eq!(v["network"], 4);
    }
}
