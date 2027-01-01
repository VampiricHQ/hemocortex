# Vendored Vampiric browser runner

Journeys vendors [Vampiric Web `framework/browser`](https://github.com/VampiricHQ/web/tree/6358b3f12ecaee5fc05bef94d78c4d011d2a7100/framework/browser) at `6358b3f12ecaee5fc05bef94d78c4d011d2a7100` under its [MIT license](LICENSE). The pinned upstream runner still provides `http.ClientFetch` without `tls.Tls`, which Blood 0.0.27 requires. This copy adds `tls.Disabled` to that provide list and a direct `tls` dependency. Other sources match the pinned revision. Framework tests are omitted.

Return to the git dependency after Vampiric Web publishes a Blood 0.0.30-compatible browser package.
