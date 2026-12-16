# Third-party research inputs

The initial Rust workspace has no external Cargo dependencies. The following projects inform the design or are used by standalone research checks. Their source checkouts, binaries, music, fonts and samples are external to this repository. Versions and exact source revisions for reproducing experiments are in the [probe guide](docs/research/probes/README.md).

| Project | Use | Upstream terms |
|---|---|---|
| JUCE 9.0.7 | Headless graph probe and native host baseline | [Module licensing and dependency inventory](https://github.com/juce-framework/JUCE/blob/9.0.7/LICENSE.md) |
| libsndfile 1.2.2 | Synthetic recording probe via system library | [License](https://github.com/libsndfile/libsndfile/blob/1.2.2/COPYING) |
| alphaTab 1.9.0 | Import and notation model probe with upstream test data read in place | [Package metadata](https://github.com/CoderLine/alphaTab/blob/v1.9.0/packages/alphatab/package.json) |
| MCP TypeScript SDK 1.30.0 and Zod 4.4.3 | Mock stdio client and server | [SDK package](https://www.npmjs.com/package/@modelcontextprotocol/sdk/v/1.30.0), [Zod package](https://www.npmjs.com/package/zod/v/4.4.3) |
| rmcp 3.15.0 | Rust protocol source review | [Workspace metadata](https://github.com/modelcontextprotocol/rust-sdk/blob/rmcp-v3.15.0/Cargo.toml) |
| Tracktion Engine with its own JUCE 9.0.5 | Alternative engine investigation | [Engine license](https://github.com/Tracktion/tracktion_engine/blob/c942622832932beac381070d1e681441c8a4947e/LICENSE.md), [JUCE license](https://github.com/juce-framework/JUCE/blob/9.0.5/LICENSE.md) |
| Ardour 9.11 | Recording and recovery reference, LADSPA header for isolated Tracktion experiment | [Copying](https://github.com/Ardour/ardour/blob/9.11/COPYING) |

Before packaging, inventory actual linked and bundled components, transitive libraries, fonts, fixtures and assets. Carry their required notices with the build. Use user-installed test plugins and keep proprietary state and sample libraries private.
