<div align="center">

<a id="readme-top"></a>

<a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0">
  <img src="docs/assets/hero-connection-banner.jpg" alt="CANITY 2.6.0 Connection — Pure C99 First-Person 3D Horror Roguelike" width="100%" />
</a>

<br/><br/>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><img src="https://img.shields.io/badge/Release-v2.6.0%20Connection-38bdf8?style=flat-square&logo=github&labelColor=0b111b" alt="Release v2.6.0 Connection" /></a>
  <a href="https://github.com/sakurapipi/CANITY/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/sakurapipi/CANITY/ci.yml?branch=main&style=flat-square&logo=githubactions&logoColor=white&label=CI&labelColor=0b111b" alt="CI Status" /></a>
  <img src="https://img.shields.io/badge/Engine-Pure%20C99%20(186%20files)-f59e0b?style=flat-square&logo=c&logoColor=white&labelColor=0b111b" alt="Pure C99 Engine" />
  <img src="https://img.shields.io/badge/Platform-Win64%20%2B%20WebAssembly-818cf8?style=flat-square&labelColor=0b111b" alt="Win64 and WebAssembly" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MITNC--1.0-34d399?style=flat-square&labelColor=0b111b" alt="MITNC-1.0 License" /></a>
</p>

<p>
  <strong>Zero external game engines. Pure C99. Pure dread.</strong><br/>
  <sub>A first-person 3D horror roguelike engineered from scratch with CPU-MT &amp; Direct3D 11 Combine rendering, 7 evolving hunter classes, single-file offline WebAssembly, and native Win64 LAN Co-op (Beta).</sub>
</p>

<p>
  <sub>
    <a href="README.md">Bilingual Home</a> ·
    <a href="README.zh-CN.md">简体中文</a> ·
    <strong>English</strong> ·
    <a href="docs/RELEASE-v2.6.0.md">v2.6.0 Notes</a> ·
    <a href="docs/HORROR3_ENVIRONMENT.md">7 Room Architectures</a>
  </sub>
</p>

<p>
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip"><img src="https://img.shields.io/badge/Download%20Windows%20x64%20(14.5%20MB)-0284c7?style=for-the-badge&logo=windows11&logoColor=white" height="36" alt="Download Windows x64" /></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html"><img src="https://img.shields.io/badge/Offline%20Single--File%20HTML%20(18.0%20MB)-4f46e5?style=for-the-badge&logo=webassembly&logoColor=white" height="36" alt="Offline Single-File HTML" /></a>&nbsp;
  <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><img src="https://img.shields.io/badge/Release%20Notes%20%26%20SHA--256-0f172a?style=for-the-badge&logo=github&logoColor=white" height="36" alt="Release Notes and SHA-256" /></a>
</p>

</div>

---

## Quick Play (`v2.6.0 Connection`)

<table>
  <tr>
    <td width="33.3%" align="center" valign="top">
      <h4>Windows x64 (Full 3D)</h4>
      <code>CANITY_v2.6.0_win64.zip</code>
      <p><sub>Extract and run <b>CANITY.exe</b> (identifies as <b>2.6.0 Connection</b>). No Go runtime or external server required. Includes CPU Only &amp; Direct3D 11 Combine paths.</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_win64.zip"><strong>Download 14.5 MB →</strong></a>
    </td>
    <td width="33.3%" align="center" valign="top">
      <h4>Offline Single-File Web</h4>
      <code>CANITY_v2.6.0_web_single.html</code>
      <p><sub>Self-contained WebAssembly HTML for instant offline single-player in any desktop browser (click canvas to enable audio) with local save import/export.</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/download/v2.6.0/CANITY_v2.6.0_web_single.html"><strong>Download 18.0 MB →</strong></a>
    </td>
    <td width="33.3%" align="center" valign="top">
      <h4>Static Web &amp; Verification</h4>
      <code>web.zip · build-manifest.json</code>
      <p><sub>Host statically or open <code>index.html</code> locally. Full SHA-256 digests for every archive and unpacked <code>CANITY.exe</code> ship in the manifest.</sub></p>
      <a href="https://github.com/sakurapipi/CANITY/releases/tag/v2.6.0"><strong>All v2.6.0 Assets →</strong></a>
    </td>
  </tr>
</table>

> [!IMPORTANT]
> - **Single-player is the official release; native co-op is Beta.** Matching Windows builds can host and join Normal or Endless rooms via the LAN lobby. Cross-router rooms require an operator-provided HTTPS signaling directory plus STUN/TURN; no hosted matchmaking service or Steam invites are bundled. Offline Web packages are single-player only.
> - **Save isolation:** Back up earlier saves before upgrading. This release retains its tested, separate save namespace at `%LOCALAPPDATA%\CANITY-2.60-Final5`.

---

## Real Engine Captures

<div align="center">
  <img src="docs/assets/connection-260-gallery.jpg" alt="CANITY 2.6.0 Connection Direct3D 11 Combine screenshots" width="100%" />
  <br/>
  <sub>Live Windows x64 Direct3D 11 Combine captures — Rust Plant wet corridor, Sector B-17 3D levers, 2.6.0 recessed fixtures &amp; wrist meter, and the 50-node Three-Path Skill Web.</sub>
</div>

---

## What Defines CANITY 2.6.0 · Connection

- **Layered Exploration, Recessed Fixtures &amp; Airlock Stations**: Vertical routes, wall-recessed physical cabinets/panels, and real-time airlock transition chambers create high-tension pursuit and extraction decisions.
- **Native Win64 LAN Co-op (Beta)**: Host or join 2–4 player Normal and Endless rooms over LAN with 4 redesigned operator models (`00 Nameless Survivor`, `01 Technician Cheng Mo`, `02 Archivist Lin Cen`, `03 Quarantine Guard Shen Yan`).
- **Dual 3D Renderers**: Toggle **`CPU Only`** (pure C99 multithreaded software 3D, `4.0 ms` maze @ 720p, zero GPU required) and **`Direct3D 11 GPU Combine`** directly in `Settings → Display → Presentation Mode` or via `CANITY_DEPTH_MODE=cpu|combine`.
- **7 Decaying Room Architectures &amp; Three-Band Sanity Audio**: Resonance Well, Debt Vault, Overload Beacon, Vital Exchange, Swap Gate, Madness Covenant, and Borrowed Heart — each with distinct physical walls and adaptive sanity soundscapes.
- **Deep Roguelike Meta-Progression**: 50-node Three-Path Skill Web (Ghost / Predator / Counter-strike), 14 mouse-wheel throwables, Risk &amp; Threat Hub (Tiers I–IV), and 6 modes (Story Prologue, Classic, Endless, Campaign, Daily Challenge, Training).

---

## Engine Architecture &amp; Benchmark

<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/engine-dark.svg" />
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/engine-light.svg" />
    <img src="docs/assets/engine-dark.svg" alt="CANITY 2.6.0 Pure C99 Engine Architecture and Benchmark" width="100%" />
  </picture>
</div>

---

## The Hunters &amp; Counterplay

| Entity | Sense | Behavior | Survival Counter |
| :--- | :---: | :--- | :--- |
| **Sound Hunter** | Sound | Blind — stalks directly toward the latest sound source. | Move quietly or throw a decoy far away to misdirect it. |
| **Light Beast** | Light | Fast — locks onto flashlight beams and burning flares. | Cut your flashlight, take cover, or toss a flare away. |
| **Thread Spider** | Web | Raises forelegs before firing a non-lethal restraining web. | Break line of sight during wind-up; wrench strike banishes it for 30s. |
| **The Collector** | Gold | Targets and steals carried gold on contact. | Separate stolen coins with the hook and recover the dropped bag. |
| **The Scavenger** | Traces | Investigates traces left by prolonged or repeated hiding. | Rotate hideouts and clear stale traces before it commits. |
| **The Warden** | Motion | Patrols extraction lanes after power is restored. | Freeze and stay silent; break line of sight during high-tier scans. |
| **Mimic** | Trap | Disguised as a supply crate — **cannot be killed**. | Reveal with Echo, flush with a wrench, break pursuit by hiding. |

---

## Controls &amp; Build from Source

- **Controls**: `WASD` Move · `Mouse / Right Stick` Look (`Home` recenter) · `Mouse Wheel` Throwables · `F` Flashlight · `R` Recharge · `Shift` Sprint · `E` Interact · `G` Charged Wrench · Hold `L` Floor guide · `1 / Space` Descend · `2` Extract · `Space` (in hideout) Rhythm calibration (`Q/W/E/R`).
- **Windows Build (MinGW-w64 GCC + Python 3.12)**:

```powershell
python -X utf8 tools/build_sources.py --check
python -X utf8 tools/build_validate.py
```

---

## License

Released under the **[MIT + NO CLAUDE License (MITNC-1.0)](LICENSE)**. Please review [LICENSE](LICENSE) before redistributing or creating derivative works.

<div align="center">
  <br/>
  <a href="https://github.com/sakurapipi/CANITY/stargazers"><img src="https://img.shields.io/github/stars/sakurapipi/CANITY?style=social" alt="Star CANITY on GitHub" /></a>
  <br/><br/>
  <sub><a href="#readme-top">↑ Back to Top</a> · <a href="README.md">Bilingual Home</a> · <a href="README.zh-CN.md">简体中文</a></sub>
</div>
