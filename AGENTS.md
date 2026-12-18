# Cyfrin Tone workspace instructions

Before closing a task that changes a feature's behavior, scope, verification, or blockers, update the relevant row in [docs/FEATURE_STATUS.md](docs/FEATURE_STATUS.md). Link to the implementation or verification and record any remaining work. Leave the tracker as is when the task has no effect on feature status.

For multitrack work, keep the [V2 checkpoint table](IMPLEMENTATION_STATUS.md#multitrack-v2-checkpoints) current. Separate deterministic fixtures, native host runs and physical interface or listening results. Run storage fault checks only in disposable sessions.

## Code comments and documentation

These rules apply to all new and modified code. Follow the C++ Core Guidelines, Doxygen and JUCE conventions, Clean Code, SOLID, DRY, KISS, YAGNI, and RAII. Prefer code whose names and types explain its purpose. Write concise comments in professional English that explain intent, reasoning, constraints, and behavior a reader would otherwise need to infer.

### Functions and types

- Write or update Doxygen-compatible documentation whenever you create or modify a meaningful C++ function. This includes public APIs, nontrivial private and protected methods, constructors with meaningful initialization, DSP processing, lifecycle methods, event handlers, callbacks, complex utilities, asynchronous operations, and thread-sensitive operations. Simple getters, setters, and trivial helpers need only as much documentation as their contracts require.
- Document public contracts in headers, implementation details in source files, internal functions at their definitions when appropriate, and shared interface contracts in the base class. Document overrides that introduce additional behavior or constraints. Keep each contract in one place.
- Use Doxygen tags where they add information. These include `@brief`, `@param`, `@return`, `@note`, `@warning`, `@pre`, `@post`, `@throws`, `@see`, and `@tparam`. Keep parameter, return, and error descriptions synchronized with the signature and implementation.
- Document meaningful classes, structs, interfaces, and enumerations at their declarations. Describe relevant responsibilities, intended use, ownership, resource lifecycle, dependencies, thread safety, architectural boundaries, assumptions, and invariants.

### DSP, real-time audio, and UI

- Explain the purpose and signal flow of DSP. Document relevant formulas, coefficients, envelopes, gain calculations, feedback, smoothing, oversampling, sample-rate dependence, stereo behavior, latency and compensation, numerical stability, and clipping protection. State relevant units and ranges, such as Hz, milliseconds, samples, dB, dBFS, linear gain, and normalized values. Explain important constants and verify formulas and algorithm references.
- Identify relevant audio-thread, JUCE message-thread, and background-worker entry points. Document ownership, synchronization, and buffer lifetimes. State where allocation, blocking, locks, file or network access, resource loading and destruction, or UI communication are restricted. Describe how shared mutable state is protected. Verify any real-time safety, thread safety, or lock-free claim before documenting it.
- Explain non-obvious JUCE component behavior, hardware rendering, parameter bindings, interaction, lifecycle, callbacks, layout and resizing, state synchronization, signal-chain editing, preset management, and communication with the audio engine.

### Inline comments and maintenance

- Use inline comments to explain complex algorithms, calculations, design decisions, edge cases, optimizations, compatibility constraints, synchronization, validation or security constraints, and necessary workarounds. Comment on the reason behind an operation when the implementation alone leaves it unclear.
- When changing code, review its existing comments. Preserve useful explanations, update changed behavior and newly introduced constraints, and remove obsolete or misleading text.
- Avoid comments that repeat names, types, or obvious assignments and control flow, as well as boilerplate, decorative banners, emojis, and commented-out dead code. Use `TODO`, `FIXME`, `NOTE`, and `WARNING` only when they convey useful information. Verify rationales, performance and safety claims, and implementation status. Leave third-party and generated code alone when the only proposed change is commentary.

### Project documentation and completion

- For significant features or architectural changes, update the relevant existing documentation. Consider `README.md`, `ARCHITECTURE.md`, `DEVELOPMENT.md`, `DSP_DESIGN.md`, `UI_DESIGN_SYSTEM.md`, `IMPLEMENTATION_STATUS.md`, `TESTING.md`, and `PERFORMANCE.md`. Use Mermaid diagrams when they materially clarify signal flow, architecture, or a workflow.
- Before completing a feature, fix, or refactor, verify documentation for new and changed functions, public contracts, and complex logic. Check units and constraints, thread and real-time requirements, and consistency with the implemented and verified behavior. Remove misleading or redundant comments. Comment quality is part of acceptance. Prioritize useful information over comment count.
