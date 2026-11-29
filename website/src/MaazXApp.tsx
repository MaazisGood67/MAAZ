import type { ReactNode } from 'react';
import { MAAZX_REPO, REPO as UPSTREAM_REPO } from './data';

type AddedGroup = {
  title: string;
  items: readonly string[];
};

type PendingItem = {
  title: string;
  text: string;
};

type CompatibilityCard = {
  label: string;
  tone: 'scope' | 'conditional' | 'supported' | 'testing';
  title: string;
  body: ReactNode;
  note: string;
};

type RoadmapItem = {
  title: string;
  text: string;
  gate: string;
};

const addedGroups: readonly AddedGroup[] = [
  {
    title: 'Native shell',
    items: [
      'Native Win32 MaazXlauncher — no WebView2',
      'Local offline identity and UUID',
    ],
  },
  {
    title: 'Discovery & integrity',
    items: [
      'Migurinth Minecraft 26.3 auto-detection',
      'JAR, index and object checksum checks',
      'Manual complete-folder fallback',
    ],
  },
  {
    title: 'Private preparation',
    items: [
      'Private cache at %LOCALAPPDATA%\\MaazX\\game\\26.3',
      'Safe assets and data extraction',
      'Hashed asset materialization',
      'Checksummed upstream data-table preparation',
    ],
  },
  {
    title: 'Launch contract',
    items: [
      'Launch flags for username, UUID, graphics API, assets and data',
    ],
  },
];

const pendingItems: readonly PendingItem[] = [
  {
    title: 'DX10 / DX10.1 renderer',
    text: 'Finish full renderer integration and validate it on feature level 10_0 hardware.',
  },
  {
    title: 'Exact Java 26.3 parity',
    text: 'Identify and close the remaining parity gaps. Exact parity is not complete.',
  },
  {
    title: 'Live UI & gameplay',
    text: 'Exercise the launcher UI, game menus and real gameplay in a live environment.',
  },
  {
    title: 'Release packaging',
    text: 'Prepare distributable artifacts and complete release sign-off after validation.',
  },
];

const compatibilityCards: readonly CompatibilityCard[] = [
  {
    label: 'Scoped',
    tone: 'scope',
    title: 'Fabric & Quilt instances',
    body: (
      <>
        Only <strong>Fabric and Quilt</strong> mod instances are in scope. The default mods folder is{' '}
        <code>%LOCALAPPDATA%\Falcon\mods</code>. Forge and NeoForge are not executed.
      </>
    ),
    note: 'This is a loader boundary, not a promise that every mod works.',
  },
  {
    label: 'Conditional',
    tone: 'conditional',
    title: 'Resource pack locations',
    body: (
      <>
        Resource packs load from <code>%APPDATA%\.minecraft\resourcepacks</code> and{' '}
        <code>%LOCALAPPDATA%\Falcon\resourcepacks</code>.
      </>
    ),
    note: 'Arbitrary resource-pack compatibility is not guaranteed.',
  },
  {
    label: 'Intended scope',
    tone: 'scope',
    title: 'Offline vs. online servers',
    body: (
      <>
        <strong>Offline-mode multiplayer is the intended scope.</strong> Online-mode servers that require a
        Mojang token are outside that path.
      </>
    ),
    note: 'Server behavior still needs live testing; this is scope, not a verified pass.',
  },
  {
    label: 'Needs live test',
    tone: 'testing',
    title: 'Mods, servers & multiplayer',
    body: (
      <>
        Multiplayer, server and mod behavior still needs live verification. No test pass or release approval is
        being claimed here.
      </>
    ),
    note: 'Use the roadmap gates below as the validation checklist.',
  },
];

const pipelineSteps = [
  { title: 'Local Migurinth 26.3', text: 'Detected on this PC' },
  { title: 'Verify SHA-1', text: 'JAR, index and object checks' },
  { title: 'Private MaazX cache', text: '%LOCALAPPDATA%\\MaazX\\game\\26.3' },
  { title: 'Upstream tables', text: 'Checksummed data preparation' },
  { title: 'Native client', text: 'Explicit launch flags' },
] as const;

const roadmapItems: readonly RoadmapItem[] = [
  {
    title: 'Finish the DX10 lane',
    text: 'Complete DX10 and DX10.1 renderer integration, then validate the lane on feature level 10_0 hardware.',
    gate: 'Renderer integration and 10_0 validation recorded',
  },
  {
    title: 'Run the real preparation path',
    text: 'Exercise the launcher and UI end to end with a real Migurinth Minecraft 26.3 installation.',
    gate: 'Launcher, UI and preparation verified live',
  },
  {
    title: 'Test the supported combination',
    text: 'Launch an offline server with a resource pack and a supported Fabric or Quilt mod.',
    gate: 'Offline server, pack and mod results documented',
  },
  {
    title: 'Close Java 26.3 parity gaps',
    text: 'Compare observed behavior with Java 26.3, fix the remaining differences and re-run the live checks.',
    gate: 'Known Java 26.3 parity gaps closed',
  },
  {
    title: 'Produce a signed-off release',
    text: 'Package the validated build with its known limits, test evidence and release approval.',
    gate: 'Release artifacts signed off',
  },
];

function MaazXNav() {
  return (
    <header className="nav">
      <div className="wrap nav-inner">
        <a className="brand" href="./" aria-label="MAAZ Projects home">
          <img src="./maaz-mark.svg" alt="" width="26" height="26" />
          <span>MAAZ</span>
        </a>
        <nav aria-label="MAAZ status sections">
          <a href="#status">Status</a>
          <a href="#compatibility">Compatibility</a>
          <a href="#pipeline">Pipeline</a>
          <a href="#roadmap">Roadmap</a>
        </nav>
        <div className="nav-actions">
          <a className="btn ghost" href="./">
            Home
          </a>
          <a className="btn primary" href={MAAZX_REPO} target="_blank" rel="noreferrer">
            GitHub <span aria-hidden="true">↗</span>
          </a>
        </div>
      </div>
    </header>
  );
}

function Hero() {
  return (
    <section className="mx-hero" aria-labelledby="maazx-title">
      <div className="mx-hero-grid" aria-hidden="true" />
      <div className="wrap mx-hero-inner">
        <div className="mx-hero-copy">
          <p className="badge mx-status-badge">
            <span className="mx-status-dot" aria-hidden="true" />
            Active development · launcher lane added
          </p>
          <h1 id="maazx-title">
            MAAZ build log.
            <span>Native launch. Clear status.</span>
          </h1>
          <p className="lead mx-hero-lead">
            MAAZ builds on Falcon with local Minecraft 26.3 preparation and mod-facing paths. The native
            launcher work is added; renderer integration and live validation are still ahead.
          </p>
          <div className="actions">
            <a className="btn primary big" href="#status">
              See what&rsquo;s added
            </a>
            <a className="btn big" href="#roadmap">
              View the roadmap
            </a>
          </div>
          <p className="meta mx-hero-meta">Windows · Minecraft 26.3 · MaazXlauncher uses native Win32, not WebView2</p>
        </div>

        <figure className="mx-hero-visual">
          <div className="mx-hero-image-wrap">
            <img
              src="./world.jpg"
              alt="Upstream Falcon world screenshot, not a MAAZ gameplay capture"
              width="854"
              height="480"
            />
            <span className="mx-image-label">Upstream baseline / Falcon 26.3</span>
          </div>
          <figcaption className="mx-snapshot">
            <div className="mx-snapshot-head">
              <img src="./maaz-mark.svg" alt="" width="42" height="42" />
              <div>
                <span>Status snapshot</span>
                <strong>MaazX native lane</strong>
              </div>
            </div>
            <ul className="mx-snapshot-list">
              <li>
                <span>Win32 launcher</span>
                <span className="mx-state mx-state-added">Added</span>
              </li>
              <li>
                <span>DX10 / DX10.1</span>
                <span className="mx-state mx-state-pending">In progress</span>
              </li>
              <li>
                <span>Mod scope</span>
                <span className="mx-state mx-state-scope">Fabric / Quilt</span>
              </li>
            </ul>
          </figcaption>
        </figure>
      </div>
    </section>
  );
}

function StatusBoards() {
  return (
    <section className="section mx-section" id="status" aria-labelledby="status-title">
      <div className="wrap">
        <div className="mx-section-head">
          <div>
            <p className="mx-eyebrow">01 / Status</p>
            <h2 id="status-title">What MaazX added. What remains.</h2>
          </div>
          <p className="section-lead">
            Two separate lanes: implemented launcher and preparation work on the left, unfinished renderer,
            parity and release work on the right.
          </p>
        </div>

        <div className="mx-board-grid">
          <article className="mx-board mx-board-added" aria-labelledby="added-title">
            <header className="mx-board-head">
              <span className="mx-board-label mx-board-label-added">Added</span>
              <h3 id="added-title">Launcher &amp; preparation</h3>
              <p>Present in the MaazX implementation.</p>
            </header>
            <div className="mx-added-groups">
              {addedGroups.map((group) => (
                <div className="mx-added-group" key={group.title}>
                  <h4>{group.title}</h4>
                  <ul className="mx-check-list">
                    {group.items.map((item) => (
                      <li key={item}>
                        <span className="mx-check" aria-hidden="true">
                          ✓
                        </span>
                        <span>{item}</span>
                      </li>
                    ))}
                  </ul>
                </div>
              ))}
            </div>
          </article>

          <article className="mx-board mx-board-pending" aria-labelledby="pending-title">
            <header className="mx-board-head">
              <span className="mx-board-label mx-board-label-pending">In progress / next</span>
              <h3 id="pending-title">Renderer, parity &amp; release</h3>
              <p>Not finished, release-tested or signed off.</p>
            </header>
            <ol className="mx-pending-list">
              {pendingItems.map((item, index) => (
                <li key={item.title}>
                  <span className="mx-pending-number" aria-hidden="true">
                    {String(index + 1).padStart(2, '0')}
                  </span>
                  <div>
                    <h4>{item.title}</h4>
                    <p>{item.text}</p>
                  </div>
                </li>
              ))}
            </ol>
          </article>
        </div>

        <p className="mx-boundary-note">
          <strong>Status rule:</strong> &ldquo;Added&rdquo; describes implementation, not a passed test or released
          build. &ldquo;Next&rdquo; describes work that is still unfinished.
        </p>
      </div>
    </section>
  );
}

function Compatibility() {
  return (
    <section className="section mx-section" id="compatibility" aria-labelledby="compatibility-title">
      <div className="wrap">
        <div className="mx-section-head">
          <div>
            <p className="mx-eyebrow">02 / Compatibility</p>
            <h2 id="compatibility-title">Supported scope, stated plainly.</h2>
          </div>
          <p className="section-lead">
            These are the current boundaries for mods, resource packs and servers. They are compatibility facts,
            not universal support guarantees.
          </p>
        </div>

        <div className="mx-compat-grid">
          {compatibilityCards.map((card) => (
            <article className="mx-compat-card" key={card.title}>
              <span className={`mx-compat-label mx-compat-label-${card.tone}`}>{card.label}</span>
              <h3>{card.title}</h3>
              <div className="mx-compat-body">{card.body}</div>
              <p className="mx-compat-note">{card.note}</p>
            </article>
          ))}
        </div>

        <aside className="mx-reality-check" aria-label="Compatibility limits">
          <span className="mx-reality-mark" aria-hidden="true">
            !
          </span>
          <div>
            <h3>Read &ldquo;supported&rdquo; narrowly.</h3>
            <p>
              Not all mods are covered. Exact Java parity is not done. DX10 is not finished. Multiplayer, server
              and mod behavior still needs live testing before a release can be signed off.
            </p>
          </div>
        </aside>
      </div>
    </section>
  );
}

function Pipeline() {
  return (
    <section className="section mx-section mx-pipeline-section" id="pipeline" aria-labelledby="pipeline-title">
      <div className="wrap">
        <div className="mx-section-head">
          <div>
            <p className="mx-eyebrow">03 / Pipeline</p>
            <h2 id="pipeline-title">From local game files to the native client.</h2>
          </div>
          <p className="section-lead">
            The preparation path keeps verification ahead of extraction and hands explicit, checksummed inputs to
            the upstream native client.
          </p>
        </div>

        <ol className="mx-pipeline" aria-label="MaazX preparation pipeline">
          {pipelineSteps.map((step, index) => (
            <li key={step.title}>
              <span className="mx-pipeline-number" aria-hidden="true">
                {String(index + 1).padStart(2, '0')}
              </span>
              <div className="mx-pipeline-copy">
                <h3>{step.title}</h3>
                <p>{step.text}</p>
              </div>
            </li>
          ))}
        </ol>
        <p className="mx-pipeline-note">
          Automatic detection is paired with a <strong>manual complete-folder fallback</strong> when that path
          cannot be used.
        </p>
      </div>
    </section>
  );
}

function Roadmap() {
  return (
    <section className="section mx-section" id="roadmap" aria-labelledby="roadmap-title">
      <div className="wrap">
        <div className="mx-section-head">
          <div>
            <p className="mx-eyebrow">04 / Roadmap</p>
            <h2 id="roadmap-title">The road to a signed-off release.</h2>
          </div>
          <p className="section-lead">
            Ordered by dependency, not by promise. Each item has a concrete exit condition; no completion dates or
            passed releases are being claimed.
          </p>
        </div>

        <div className="mx-roadmap-grid">
          <ol className="mx-roadmap-list">
            {roadmapItems.map((item, index) => (
              <li key={item.title}>
                <span className="mx-roadmap-number" aria-hidden="true">
                  {index + 1}
                </span>
                <div className="mx-roadmap-copy">
                  <h3>{item.title}</h3>
                  <p>{item.text}</p>
                  <p className="mx-roadmap-gate">
                    <span>Exit condition</span>
                    {item.gate}
                  </p>
                </div>
              </li>
            ))}
          </ol>

          <aside className="mx-release-gate" aria-labelledby="release-gate-title">
            <img src="./maaz-mark.svg" alt="" width="58" height="58" />
            <p className="mx-eyebrow">Final gate</p>
            <h3 id="release-gate-title">Signed-off, not assumed.</h3>
            <p>
              Release packaging follows the DX10 lane, real Migurinth 26.3 preparation, the supported mod and
              server checks, and parity review.
            </p>
            <a className="btn primary" href={MAAZX_REPO} target="_blank" rel="noreferrer">
              Follow the source <span aria-hidden="true">↗</span>
            </a>
          </aside>
        </div>
      </div>
    </section>
  );
}

function MaazXFooter() {
  return (
    <footer className="footer mx-footer">
      <div className="wrap">
        <div className="mx-footer-top">
          <a className="brand" href="./" aria-label="Back to the MAAZ Projects homepage">
            <img src="./maaz-mark.svg" alt="" width="26" height="26" />
            <span>MAAZ</span>
          </a>
          <div className="mx-footer-links">
            <a href="./">Homepage</a>
            <a href={MAAZX_REPO} target="_blank" rel="noreferrer">
              GitHub
            </a>
          </div>
        </div>
        <p>
          MAAZ is an independent project based on{' '}
          <a href={UPSTREAM_REPO} target="_blank" rel="noreferrer">
            Falcon
          </a>{' '}
          by itarqos5 and contributors. It is not affiliated with Mojang Studios or Microsoft. Minecraft is a
          trademark of Mojang Synergies AB.
        </p>
        <p>Apache License 2.0 · Upstream attribution and third-party notices remain applicable.</p>
      </div>
    </footer>
  );
}

export default function MaazXApp() {
  return (
    <div className="mx-page">
      <a className="mx-skip" href="#maazx-main">
        Skip to content
      </a>
      <MaazXNav />
      <main id="maazx-main">
        <Hero />
        <StatusBoards />
        <Compatibility />
        <Pipeline />
        <Roadmap />
      </main>
      <MaazXFooter />
    </div>
  );
}
