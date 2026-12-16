# LibreCompose — development handoff

Updated 16 December 2026 · [Repository](https://github.com/jecacs/librecompose) · [Build instructions](README.md#start-here) · [Development plan](docs/development.md) · [Architecture decisions](docs/adr/0001-project-and-engine.md)

**Resume at M0.1 in `crates/project-core`.** The initial research review and the Rust workspace setup are complete. The [November brief](docs/archive/brief-2026-11-03.md) preserves the original product decisions, technical questions and test ideas. Its instructions to restart research, milestone numbering and proposed ZIP workflow are historical. Use the current development plan for sequencing and ADR 0001 for prototype decisions.

## What we are building

LibreCompose is an open-source, AI-first professional digital audio workstation for Linux and macOS. A musician should be able to compose in standard notation and linked tablature, import Guitar Pro files, play virtual instruments, record multiple tracks, mix through VST3 effects and master a release. Standard notation and TAB both belong in the first editable version. A project may also consist entirely of recorded audio.

The defining workflow is to select a passage and a take, ask an agent over MCP for two playable alternatives, audition each against the recording, and keep one with a single undoable edit. The musician decides what the agent may read, hear and change. Recording and editing must work offline without an AI account.

## Where the design stands

| Status | Direction |
|---|---|
| Owner decisions | Rust core, JUCE for native audio and VST3 hosting, AGPLv3, Linux and macOS. The domain `librecompose.org` is already acquired. The workspace uses `AGPL-3.0-only`. |
| Project model | Rust owns project identity, musical meaning, transactions and history. The UI and MCP share one command path. One note drives notation, TAB and playback. A new edit never rewrites an original take. |
| Time and storage | Keep exact musical positions, source frames and sample rates separate. Make clip anchoring explicit. Prototype a project directory with append-only media and a recovery journal. Use archives for collection. |
| Audio and agent access | Start with a separate native helper and one JUCE device clock. Keep AI, IPC and file writes outside callbacks. A request for an exclusive render while recording returns busy. No agent operation silently stops a take. |
| Open choices | Compare JUCE's graph with a derived Tracktion Engine session before choosing one production engine. Evaluate Tauri 2, React/TypeScript, alphaTab and Rust rmcp through independent integration checks. |

[ADR 0001](docs/adr/0001-project-and-engine.md) records the reasons, operation conflicts and conditions for revisiting these decisions. The [studio](docs/research/studio-architecture.md) and [MCP](docs/research/ai-first-mcp.md) studies expand the [initial architecture review](docs/research/architecture-review.md).

## What runs today

From the repository root, run

```sh
./scripts/doctor.sh
./scripts/check.sh
cargo test --workspace --locked --offline --release
```

The [Rust library](crates/project-core/src/lib.rs) normalizes nonnegative rational quarter-note positions, converts an absolute position at constant integer tempo to a frame with one rounding step, and locates events in half-open audio blocks. Nine tests passed on Linux in debug and release. A separate copy passed the common checks with an empty Cargo cache and no research trees.

The [standalone probes](docs/research/probes/README.md) tested JUCE delay compensation, interrupted synthetic WAV files, selected alphaTab imports and a mock MCP exchange. The [run record](docs/development.md#preparation-results) distinguishes these observations from application capabilities. There is no working score editor, tempo map, native host, recorder or LibreCompose MCP server yet. Real device, plugin, WebView, model audio forwarding and macOS checks remain open.

The application repository is `librecompose/`. The optional sibling `../librecompose-refs/` holds research checkouts. Keep it outside the product build and Git history.

## Next development session

The [M0 plan](docs/development.md#implementation-order) starts with one guitar note. Its [eight-bar example](docs/development.md#shared-musical-example) gives expected pitches, frames and transaction outcomes. M1 connects the parts in a studio workflow.

```text
Continue LibreCompose at M0.1. Read README.md, docs/development.md and
docs/adr/0001-project-and-engine.md. Check the current sources and tests first.
In crates/project-core, model the smallest in-memory 4/4 guitar example with
stable project, part, staff, measure, voice, event and note identities.
Use BeatPosition for the onset. Preserve written E5, sounding E4 (MIDI 64)
and string 1 fret 0 as one consistent note. Prove the example in Rust tests.
Leave UI, MCP transport, native audio and persistence for their planned steps.
Run the common checks and release tests. Update the development plan with
what actually passed and the next pending step.
```
