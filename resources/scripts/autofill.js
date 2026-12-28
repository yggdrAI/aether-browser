// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Fills contact details into the form around the field in use, when the user
// asks for it. Lives in AETHER's own script world, which pages cannot see.
window.__aetherForm = (() => {
    // Our name for a detail: [autocomplete tokens, words in the field's name]
    const kinds = {
        email: [["email"], /e-?mail/],
        phone: [["tel", "tel-national"], /phone|mobile|\btel/],
        firstName: [["given-name"], /first-?_?name|given|vorname|prenom/],
        lastName: [["family-name"], /last-?_?name|surname|family|nachname/],
        company: [["organization"], /company|organi[sz]ation|firma/],
        street: [["street-address", "address-line1"], /street|address-?_?(line)?-?_?1|^address$|strasse/],
        postcode: [["postal-code"], /zip|post-?_?(al)?-?_?code|\bplz/],
        city: [["address-level2"], /city|town|\bort\b/],
        region: [["address-level1"], /state|region|province/],
        country: [["country", "country-name"], /country|\bland\b/],
        name: [["name"], /full-?_?name|your-?_?name|^name$/]
    };
    // Only what can be seen is filled: hidden fields are a known way to collect more than was meant.
    const visible = e => {
        const r = e.getBoundingClientRect();
        return r.width > 8 && r.height > 8 && r.right > 0 && r.bottom + scrollY > 0 && !e.disabled && !e.readOnly
            && e.checkVisibility({ opacityProperty: true, visibilityProperty: true });
    };
    const kindOf = e => {
        const tokens = e.autocomplete.toLowerCase().split(/\s+/);
        for (const k in kinds) if (kinds[k][0].some(t => tokens.includes(t))) return k;
        if (e.autocomplete && !/^(on|off)$/.test(e.autocomplete)) return ""; // the page says it is something else
        const words = [e.name, e.id, e.labels?.[0]?.textContent?.trim(), e.placeholder].filter(Boolean).map(w => w.toLowerCase());
        for (const k in kinds) if (words.some(w => kinds[k][1].test(w))) return k;
        return "";
    };
    const put = (e, value) => {
        if (e instanceof HTMLSelectElement) {
            const wanted = value.toLowerCase(), o = [...e.options].find(o => o.value.toLowerCase() === wanted || o.text.trim().toLowerCase() === wanted);
            if (!o) return false;
            e.value = o.value;
        } else {
            const type = e instanceof HTMLTextAreaElement ? HTMLTextAreaElement : HTMLInputElement;
            Object.getOwnPropertyDescriptor(type.prototype, "value").set.call(e, value);
        }
        for (const type of ["input", "change"]) e.dispatchEvent(new Event(type, { bubbles: true }));
        return true;
    };
    return {
        fill: details => {
            const from = document.activeElement, form = from?.form ?? document;
            let filled = 0;
            for (const e of form.querySelectorAll("input,select,textarea")) {
                if (e.localName === "input" && !/^(text|email|tel|search|)$/.test(e.type)) continue;
                const value = details[kindOf(e)];
                if (value && visible(e) && (e === from || !e.value || e.localName === "select") && put(e, value)) ++filled;
            }
            return filled;
        }
    };
})();
