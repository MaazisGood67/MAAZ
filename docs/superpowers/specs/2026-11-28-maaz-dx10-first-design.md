# MAAZ DX10-First Product and Portfolio Design

Date: 2026-11-28  
Status: Approved direction; implementation plan pending user review of this spec

## Purpose

Turn the current Falcon-derived tree into **MAAZ**, a native C++ Minecraft client with its own launcher, original user interface, original project portfolio, and a real Direct3D 10 rendering path for the owner's low-end Windows laptop.

The delivery order is:

1. Real DX10 compatibility and hardware validation.
2. Original MAAZ launcher, name, logo, and interface.
3. Original MAAZ Projects website on zero-cost hosting.
4. Function-by-function parity tuning after the owner tests the DX10 build.

This is a program-level design. Implementation is decomposed into separate plans, with DX10 as the first plan and the launcher/site work proceeding only where it does not touch the renderer lane.

## Current evidence and constraints

- Tracked `src/platform/window.cpp:111-123` still changes `GraphicsApi::Direct3D10` to OpenGL and reports that the full renderer is not linked.
- `docs/DX10.md:7-13` describes device/swapchain scaffolding but marks the full GL emulator unfinished.
- OpenCode owns the uncommitted DX10 renderer lane. This plan does not authorize editing `include/falcon/dx/**`, `src/dx/**`, or `src/platform/window.cpp` while that lane is active.
- The Windows workflow already refuses to publish a combined DX10 artifact while the OpenGL fallback remains.
- No frame-rate comparison with vanilla Java has been measured. Existing performance numbers are hardware-specific and do not establish DX10 performance.
- Mojang jars, assets, decompiled dumps, and proprietary game data must never be committed.

## Product identity

### Public MAAZ identity

- Product name: **MAAZ**.
- Launcher name: **MAAZ Launcher**.
- Portfolio name: **MAAZ Projects**.
- Visual direction: original dark graphite interface with electric lime and cyan accents, angular MAAZ wordmark, project cards, hardware status, and large primary actions.
- The Falcon bird/icon and copied Falcon website layout are not reused as MAAZ identity assets.
- Public executable and release names may use MAAZ after the renderer and launcher gates pass.

### Internal compatibility

- Internal namespaces, include paths, symbols, and CMake target IDs such as `falcon::` and `falcon_client` remain unless a change is technically necessary.
- Existing user data paths are migrated rather than silently abandoned.
- The native launcher remains offline-first and does not require Microsoft sign-in or WebView2.

### Authorship and attribution

- MAAZ owns new MAAZ-specific code, design, launcher work, and website content.
- The project remains Apache-2.0. Existing copyright, license, and attribution notices are preserved.
- Public documentation includes a separate factual `Based on Falcon` credit naming the upstream project and contributors.
- Mojang/Microsoft non-affiliation notices remain prominent.
- Required third-party licenses and notices ship with distributed binaries and website dependencies.

## DX10 architecture and acceptance gates

### Renderer integration

The DX10 integration step begins only after the renderer owner hands off a stable backend or explicitly transfers ownership. The integration must:

1. Wire `dx::start(...)` into window creation for `GraphicsApi::Direct3D10`.
2. Create an `ID3D10Device`, swap chain, render target, and present path without an OpenGL context.
3. Remove the DX10-to-OpenGL fallback. Unsupported hardware receives a clear error, not a silently mislabeled renderer.
4. Route clearing, texture upload, GUI atlas sprites, and presentation through the DX10 backend.
5. Preserve feature level 10.0 and shader model 4.0 compatibility for the target Intel Ironlake-class GPU.
6. Keep the existing widget behavior tests for button and checkbox focus/hover states.

### Verification

- CI must build the client, run widget and offline-launcher tests, and retain the DX10 source gate.
- PE imports for `d3d10` and `dxgi` remain necessary but are not treated as proof of rendering.
- A real Windows runtime smoke must create the DX10 device, render frames, and report the selected feature level.
- The owner must test the resulting build on the target laptop before DX10 is marked compatible.
- No DX10 game artifact is published before the source gate and runtime smoke pass.
- Performance and parity claims remain unverified until measured on the owner's hardware.

## MAAZ Launcher

The current native Win32 launcher is the base. Its approved scope is:

- Offline username and Java-compatible offline UUID.
- Local Migurinth Minecraft 26.3 detection.
- SHA-1 verification for the client jar and official asset index.
- Safe extraction limited to `assets/` and `data/`.
- Private `%LOCALAPPDATA%\MAAZ\game\26.3` cache after a migrated path is introduced.
- Hashed asset-object materialization and verified Falcon data-table reuse.
- Manual assets/complete-game folder fallback with normalized paths.
- `--assets`, `--data`, `--username`, `--uuid`, and `--graphics-api direct3d10` launch flags.
- Cancellation-safe preparation shutdown and reparse-point containment.

The public UI receives an original MAAZ wordmark, status cards, hardware/DX10 state, and project launcher cards. Internal `maazx` identifiers may remain during the transition.

## MAAZ Projects website

The new site is an original portfolio, not a reskinned Falcon homepage.

### Information architecture

- Home: MAAZ identity, current focus, and verified status.
- Projects: cards for the native client, launcher, DX10 work, and future MAAZ projects.
- DX10: implementation status, target hardware, test evidence, and known limits.
- Downloads: only verified artifacts, clearly separating launcher previews from game releases.
- Roadmap: DX10, launcher, parity, and release gates.
- About: the owner's development story and project credit.

### Design

- Original MAAZ logo and typography.
- Dark graphite base with electric lime/cyan highlights.
- Project-card layout inspired by modern developer portfolios, with MAAZ-specific composition and content.
- Responsive layouts, keyboard access, reduced-motion support, and no unnecessary animation.
- Every performance, compatibility, and parity statement links to evidence or is labeled unverified.

### Hosting

- Use zero-cost static hosting with a free provider subdomain.
- A custom domain is optional later; no provider is represented as guaranteeing a lifetime free custom domain.
- Deployment requires the owner's chosen hosting account and authorization.
- The site must build successfully in CI before deployment.

## Delivery sequence

1. Finish launcher hardening, tests, CI, and verified launcher artifact.
2. Review DX10 backend readiness without modifying the active renderer lane.
3. On explicit handoff, integrate DX10 and run build/runtime acceptance gates.
4. Apply the original MAAZ identity to the launcher and public client surfaces.
5. Build and browser-test the original MAAZ Projects website.
6. Deploy to the authorized free hosting account.
7. Publish a launcher preview only after its gates pass; publish a game release only after DX10 hardware validation.
8. Use the owner's function-by-function test report to drive parity work.

## Definition of done

- DX10 renders real frames on the target laptop without OpenGL fallback.
- MAAZ Launcher prepares and launches local Minecraft 26.3 data offline with verified checksums.
- The MAAZ Projects website is original, responsive, evidence-based, and deployed at an authorized free address.
- License and upstream attribution remain intact.
- CI passes all launcher, widget, website, and DX10 publication gates.
- No performance or parity claim exceeds the available evidence.
