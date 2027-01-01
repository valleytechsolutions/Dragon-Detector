# Completed web-flasher installs

The separate install-counter Worker is deployed. The January 1, 2027 update
adds daily completion limits while preserving the existing baseline, measured
completions and retry IDs. Its production endpoint was checked with read-only
requests before and after deployment; the total stayed at 2,778.

The top-right **INSTALLS** counter includes an owner-requested starting total of
**2,156**, carried forward on October 27, 2026. Successful firmware writes reported
by the web installer since October 26 are added to that baseline on the two production origins.
Updates and reinstalls count. Page loads, firmware downloads, cancelled/failed
writes, USB clock-only setup and personal-theme-only uploads do not.

The original page-visit data remains in its separate service. The carried-forward
2,156 is the owner's chosen baseline, not a reconstruction of historical installs
from visits. It is stored separately from newly measured completions, so existing
completions and retry IDs are preserved. The tooltip identifies the carry-forward.
Command-line, M5Burner, Tuya-tool and other external installs are not observed.

## Completion and storage

The pinned ESP Web Tools dialog reports its `finished` write state. Completion
is reported once per flash attempt, including when the subsequent clock setup
is disabled or the USB reopen fails. Closing the dialog cannot count it again.
The counter never blocks flashing, clock verification or personal-theme setup.

The browser creates one random ID per completion and retries a transient delivery
failure once using that same ID. A SQLite insertion and trigger update the total
atomically; duplicate delivery cannot increment twice. Random retry IDs expire
after seven days. To limit repeated submissions, the Worker processes the
connecting IP address and stores only a daily salted hash of its IPv4 address
or IPv6 /64 prefix. The hash and salt expire with the first request of the next
UTC day. The application does not store the address, a visitor ID, device serial,
board identity or cookie. Worker request logging stays disabled. Cloudflare
still processes requests as the infrastructure provider.

This is a count of browser-reported completions, not cryptographic proof of
unique devices. CORS restricts browser writes to the production sites, but an
automated client can imitate requests. New completions are limited to ten per
sender and 1,000 in total per UTC day; retries of already counted IDs do not
consume the allowance. Shared connections can reach the same sender limit.
Network outages, these limits or closing the page before delivery can undercount.
Unknown/unavailable totals display a dash.

## Endpoints and deployment

Worker: `services/install-counter/`; production endpoint:
`https://dragon-detector-installs.valleytechsolutions-dd.workers.dev/installs`.
GET reads the total `count`, carried-forward `baseline` and measured `recorded`
completions without incrementing. POST accepts a JSON UUID-v4 `id` from
`https://valleytechsolutions.github.io` or
`https://valleytech-dragon-detector.pages.dev`. Local and preview sites only read.
The old visit service is untouched and may still receive page-load requests
from cached old pages. Current source uses only the new install service.

The new Worker is `dragon-detector-installs`, with class `InstallCounter`, binding
`INSTALLS`, migration `v1` and named instance `dragon-detector-flasher-installs`.
Preserve these after first deployment to retain the total. The singleton
`install_baseline` row is inserted only if absent; restarting or redeploying
cannot add it again or overwrite measured completions. The counter update was
deployed before the updated website. No firmware rebuild is required for the
counter service itself.

`tests/install-counter.test.js` exercises real SQLite, concurrent completions,
lost-response deduplication, baseline migration with existing completions, restart persistence, origin checks, bad
requests, stale reads and failure handling. `tests/clock-verification.test.js`
covers success-only reporting and independent USB/clock handoff behavior.
