#!/usr/bin/env bash
# The common development check has no native, GUI or reference-tree dependencies.
set -euo pipefail
CDPATH= cd -- "$(dirname -- "$0")/.."

export RUSTUP_AUTO_INSTALL=0 CARGO_NET_OFFLINE=true
cargo fmt --all --check
cargo clippy --workspace --all-targets --locked -- -D warnings
cargo test --workspace --locked
