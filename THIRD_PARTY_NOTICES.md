# Third-Party Notices

TurboAgent first-party code is licensed under the Apache License 2.0.
The components below retain their upstream license terms.

| Component | Repository path | Upstream license | Notes |
| --- | --- | --- | --- |
| CRoaring | `vendor/croar/` | Apache-2.0 OR MIT | License notices are embedded in the amalgamated source. |
| cxml | `vendor/cxml/` | MIT | See `vendor/cxml/LICENSE.txt`. |
| MIR | `vendor/mir/` | MIT | See `vendor/mir/LICENSE`. |
| Monocypher | `vendor/monocypher/` | BSD-2-Clause OR CC0-1.0 | License notices are embedded in the upstream source. |
| SDS | `vendor/sds/` | BSD-2-Clause | See `vendor/sds/LICENSE`. |
| SQLite Lemon parser generator | `tools/lemon/` | Public-domain dedication | The source headers explicitly disclaim copyright. |

The SDK also ships DataBind rebuilt from SaltsUtils and, in the Praktor profile, Praktor rebuilt from its release source. Source tags and revisions are recorded in [the SDK lock](slates/sdk-lock.json). Their upstream license and notice files accompany the native SDK. The PCRE2 8-bit library comes from the selected vcpkg-cache release.

Dependencies downloaded by vcpkg or another package manager are not relicensed
by TurboAgent and remain governed by their respective upstream licenses.
