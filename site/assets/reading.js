// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// What this browser kept of the site as it was, put away before the first
// paint. A file of its own: the pages' Content-Security-Policy runs no inline
// script. To delete whole after 2027-01-31, with its line in build_site.py's
// page() (workbench plans/aurore/suivi.md).

// The "light reading" of the documentation, chosen by a button until both
// themes followed the system's.
try { localStorage.removeItem('aurore-reading'); } catch (e) { /* storage refused */ }

// The language a visitor chose before boreale-site's lang.js, which keeps it
// as "boreale-lang", the menu's data-lang (the folder, "en-US" for English):
// the old "aurore-lang" (a code, "en" or "fr" from the site's two-language
// days) moved there once, then removed. Here rather than in site.js: this
// file runs in <head> before lang.js, whose first visit reads the choice.
(function () {
  try {
    var old = localStorage.getItem('aurore-lang');
    if (old === null) return;
    var code = old.toLowerCase();
    var known = ['en-us', 'fr', 'fr-ca', 'de', 'es', 'es-419', 'it', 'nl', 'pt', 'pt-br', 'ru', 'ja', 'ko',
      'zh-hans', 'zh-hant'];
    var folder = code === 'en' || code === 'en-us' ? 'en-US' : known.indexOf(code) >= 0 ? code : null;
    if (folder && localStorage.getItem('boreale-lang') === null) localStorage.setItem('boreale-lang', folder);
    localStorage.removeItem('aurore-lang');
  } catch (e) { /* storage refused: nothing kept */ }
})();
