// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Finds login forms. Runs in AETHER's own script world, which pages cannot
// see or call. Nothing is filled in before the user asks for it.
window.__aetherLogin = (() => {
    let entered = null;
    const shown = e => e.offsetWidth > 0 && e.offsetHeight > 0 && !e.disabled && !e.readOnly;
    const secret = () => [...document.querySelectorAll("input[type=password]")].filter(shown);
    const nameFor = field => {
        const all = [...(field.form ?? document).querySelectorAll("input")].filter(e => shown(e) && /^(text|email|tel|url|)$/.test(e.type));
        const before = all.filter(e => e.compareDocumentPosition(field) & Node.DOCUMENT_POSITION_FOLLOWING);
        return before.find(e => /user|email/.test(e.autocomplete)) ?? before.at(-1) ?? null;
    };
    const note = () => {
        // Two different passwords mean one is being changed; the last one is the new one.
        const field = secret().filter(e => e.value).at(-1);
        if (field) entered = { user: nameFor(field)?.value ?? "", password: field.value };
    };
    addEventListener("submit", note, true);
    addEventListener("click", e => { if (e.isTrusted && e.target.closest?.("button,input[type=submit],[role=button]")) note(); }, true);
    addEventListener("keydown", e => { if (e.isTrusted && e.key === "Enter") note(); }, true);
    const put = (field, value) => {
        field.focus();
        Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value").set.call(field, value);
        for (const type of ["input", "change"]) field.dispatchEvent(new Event(type, { bubbles: true }));
    };
    return {
        present: () => secret().length > 0,
        take: () => { const e = entered; entered = null; return e; },
        fill: (user, password) => {
            const field = secret()[0];
            if (!field) return false;
            const name = nameFor(field);
            if (name && user) put(name, user);
            put(field, password);
            return true;
        }
    };
})();
