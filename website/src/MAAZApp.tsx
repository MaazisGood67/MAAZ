import { DEV_REPO, MAAZ_PROFILE, REPO as UPSTREAM_REPO } from './data';

const reasons = [
  {
    title: 'Older hardware still matters.',
    text: 'MAAZ Client targets Direct3D 10 instead of pretending every laptop can run a newer renderer. The target laptop gets a real test, not a promise.',
  },
  {
    title: 'Offline should feel normal.',
    text: 'Use a local player name and local game files for offline-mode play. No Microsoft account is required for that path; online-mode servers are outside scope.',
  },
  {
    title: 'Familiar does not mean fake.',
    text: 'The goal is Java 26.3 behavior, checked function by function. Mods, resource packs, and servers are tested only inside the stated limits.',
  },
  {
    title: 'Status should mean something.',
    text: 'Built, testing, and verified are different labels. No download, parity, or performance claim appears before the evidence exists.',
  },
] as const;

const roadmap = [
  {
    title: 'Prove rendered pixels',
    text: 'Pass real framebuffer, copy-buffer, atlas-part, and Texture3D pixel tests.',
    gate: 'Rendered-pixel CTest is green',
  },
  {
    title: 'Own the native window lifecycle',
    text: 'Wire DX10 start, resize, present, and stop without an OpenGL fallback.',
    gate: 'Native lifecycle smoke is green',
  },
  {
    title: 'Enter a real server world',
    text: 'Join an offline-mode 26.3 server and reach a stable rendered world on the client.',
    gate: 'Server join and world-ready evidence recorded',
  },
  {
    title: 'Validate the target laptop',
    text: 'Run the candidate on the owner’s older DX10 hardware and record the result.',
    gate: 'Owner hardware test signed off',
  },
  {
    title: 'Close parity and release gaps',
    text: 'Document known differences, verify artifacts, and approve a release only after the gates pass.',
    gate: 'Release evidence and approval recorded',
  },
] as const;

function MAAZNav() {
  return (
    <header className="maaz-nav">
      <div className="maaz-wrap maaz-nav-inner">
        <a className="maaz-brand" href="#top" aria-label="MAAZ Projects home">
          <img src="./maaz-mark.svg" alt="" width="34" height="34" />
          <span>
            <strong>MAAZ</strong>
            <small>PROJECTS</small>
          </span>
        </a>
        <nav className="maaz-nav-links" aria-label="MAAZ Projects sections">
          <a href="#projects">Projects</a>
          <a href="#why">Why</a>
          <a href="#dx10">DX10</a>
          <a href="#roadmap">Roadmap</a>
          <a href="#about">About</a>
        </nav>
        <a className="maaz-nav-github" href={MAAZ_PROFILE} target="_blank" rel="noreferrer">
          GitHub <span aria-hidden="true">↗</span>
        </a>
      </div>
    </header>
  );
}

function Hero() {
  return (
    <section className="maaz-hero" id="top" aria-labelledby="maaz-title">
      <div className="maaz-hero-grid" aria-hidden="true" />
      <div className="maaz-wrap maaz-hero-inner">
        <div className="maaz-hero-copy">
          <p className="maaz-kicker">
            <span aria-hidden="true" />
            Independent native software · In development
          </p>
          <h1 id="maaz-title">
            Native worlds.
            <span>Personal tools.</span>
            No shortcuts.
          </h1>
          <p className="maaz-hero-lead">
            I’m Maaz. MAAZ Projects is my workshop for a C++ Minecraft client, an offline-first Windows
            launcher, and a real Direct3D 10 path for older hardware.
          </p>
          <div className="maaz-actions">
            <a className="maaz-btn maaz-btn-primary" href="#projects">
              Meet MAAZ Client <span aria-hidden="true">↓</span>
            </a>
            <a className="maaz-btn" href="#dx10">
              Read the DX10 status
            </a>
          </div>
          <p className="maaz-stack">C++20 / Win32 / Direct3D 10 / Offline-first</p>
        </div>

        <aside className="maaz-console" aria-label="Current MAAZ development status">
          <div className="maaz-console-top">
            <span>maaz://status</span>
            <span className="maaz-console-live">DEV BUILD</span>
          </div>
          <div className="maaz-console-mark" aria-hidden="true">
            M
          </div>
          <dl className="maaz-console-list">
            <div>
              <dt>device + resize</dt>
              <dd className="maaz-state-pass">Local smoke passed</dd>
            </div>
            <div>
              <dt>rendered pixels</dt>
              <dd className="maaz-state-active">In progress</dd>
            </div>
            <div>
              <dt>server world</dt>
              <dd>Not yet verified</dd>
            </div>
            <div>
              <dt>target laptop</dt>
              <dd>Owner test pending</dd>
            </div>
          </dl>
          <p className="maaz-console-note">No public game release. No Java parity claim.</p>
        </aside>
      </div>
    </section>
  );
}

function DX10Status() {
  return (
    <section className="maaz-section maaz-dx10" id="dx10" aria-labelledby="dx10-title">
      <div className="maaz-wrap">
        <div className="maaz-section-head">
          <div>
            <p className="maaz-eyebrow">01 / Current focus</p>
            <h2 id="dx10-title">DX10 is the gate, not a slogan.</h2>
          </div>
          <p>
            A development-PC feature-level 10.0 device and resize smoke passed locally. The public
            reproducible run is not published yet; this does not prove rendered gameplay or compatibility
            on the target laptop.
          </p>
        </div>

        <div className="maaz-status-grid">
          <article className="maaz-status-card maaz-status-pass">
            <span>Runtime start</span>
            <strong>Local smoke passed</strong>
            <p>DX10 device, feature level, swap-chain resize, and state cleanup were exercised locally; public CI evidence is pending.</p>
          </article>
          <article className="maaz-status-card maaz-status-active">
            <span>Rendered output</span>
            <strong>In progress</strong>
            <p>Framebuffer, copy-buffer, atlas, and Texture3D pixel tests are the next proof.</p>
          </article>
          <article className="maaz-status-card">
            <span>Real multiplayer</span>
            <strong>Not yet verified</strong>
            <p>A real offline server must see the join and the client must reach a rendered world.</p>
          </article>
          <article className="maaz-status-card">
            <span>Target hardware</span>
            <strong>Owner test pending</strong>
            <p>Development-PC results are not a claim about the older Intel-class DX10 laptop.</p>
          </article>
        </div>

        <p className="maaz-evidence-note">
          <strong>Evidence rule:</strong> compilation is not rendering, a socket is not a world, and a smoke test is
          not a release.
        </p>
      </div>
    </section>
  );
}

function Projects() {
  return (
    <section className="maaz-section maaz-projects" id="projects" aria-labelledby="projects-title">
      <div className="maaz-wrap">
        <div className="maaz-section-head">
          <div>
            <p className="maaz-eyebrow">02 / Project shelf</p>
            <h2 id="projects-title">One project. A clear purpose.</h2>
          </div>
          <p>
            MAAZ Client is the only game project listed here. It is in development, so this site shows
            evidence and limits instead of download buttons.
          </p>
        </div>

        <article className="maaz-project-card maaz-project-featured maaz-tone-lime">
          <div className="maaz-project-top">
            <span className="maaz-project-number">01</span>
            <span className="maaz-project-status">In development</span>
          </div>
          <h3>MAAZ Client</h3>
          <p>
            A Falcon-derived C++ client for Direct3D 10, local offline play, and function-by-function Java
            26.3 parity. It is not finished, and no parity or performance result is claimed before it is
            measured.
          </p>
          <ul className="maaz-tag-list" aria-label="MAAZ Client technologies">
            <li>C++20</li>
            <li>Minecraft 26.3</li>
            <li>DX10</li>
            <li>Offline-first</li>
          </ul>
          <div className="maaz-project-links">
            <a href="#dx10">
              See the renderer gate <span aria-hidden="true">↗</span>
            </a>
            <a href="./maazx.html">
              Read the detailed status <span aria-hidden="true">↗</span>
            </a>
          </div>
        </article>
      </div>
    </section>
  );
}

function Why() {
  return (
    <section className="maaz-section maaz-why" id="why" aria-labelledby="why-title">
      <div className="maaz-wrap">
        <div className="maaz-section-head">
          <div>
            <p className="maaz-eyebrow">03 / Why it exists</p>
            <h2 id="why-title">Why I’m building MAAZ.</h2>
          </div>
          <p>Four plain reasons. No hype, no fake benchmarks, and no promise that the work is finished.</p>
        </div>

        <div className="maaz-reason-grid">
          {reasons.map((reason, index) => (
            <article className="maaz-reason-card" key={reason.title}>
              <span>{String(index + 1).padStart(2, '0')}</span>
              <h3>{reason.title}</h3>
              <p>{reason.text}</p>
            </article>
          ))}
        </div>
      </div>
    </section>
  );
}

function Roadmap() {
  return (
    <section className="maaz-section maaz-roadmap" id="roadmap" aria-labelledby="roadmap-title">
      <div className="maaz-wrap maaz-roadmap-grid">
        <div>
          <p className="maaz-eyebrow">04 / Ordered by dependency</p>
          <h2 id="roadmap-title">The road to a real release.</h2>
          <ol className="maaz-roadmap-list">
            {roadmap.map((item, index) => (
              <li key={item.title}>
                <span>{String(index + 1).padStart(2, '0')}</span>
                <div>
                  <h3>{item.title}</h3>
                  <p>{item.text}</p>
                  <small>
                    <b>Exit gate</b> {item.gate}
                  </small>
                </div>
              </li>
            ))}
          </ol>
        </div>
        <aside className="maaz-release-card" aria-labelledby="release-title">
          <img src="./maaz-mark.svg" alt="" width="64" height="64" />
          <p className="maaz-eyebrow">Release rule</p>
          <h3 id="release-title">Signed off, not assumed.</h3>
          <p>
            The game stays unpublished until rendering, server entry, target-hardware testing, and known parity
            limits are documented.
          </p>
          <a className="maaz-btn maaz-btn-primary" href={DEV_REPO} target="_blank" rel="noreferrer">
            Development source <span aria-hidden="true">↗</span>
          </a>
        </aside>
      </div>
    </section>
  );
}

function Downloads() {
  return (
    <section className="maaz-section maaz-downloads" id="downloads" aria-labelledby="downloads-title">
      <div className="maaz-wrap maaz-download-panel">
        <div>
          <p className="maaz-eyebrow">05 / Downloads</p>
          <h2 id="downloads-title">No public downloads yet.</h2>
          <p>
            Launcher previews and game candidates remain unpublished until their build, runtime, and hardware
            gates pass. When artifacts are ready, checksums and known limits will ship with them.
          </p>
        </div>
        <div className="maaz-download-actions">
          <a className="maaz-btn" href={MAAZ_PROFILE} target="_blank" rel="noreferrer">
            GitHub profile <span aria-hidden="true">↗</span>
          </a>
          <a className="maaz-btn maaz-btn-primary" href="#roadmap">
            See what comes first
          </a>
        </div>
      </div>
    </section>
  );
}

function About() {
  return (
    <section className="maaz-section maaz-about" id="about" aria-labelledby="about-title">
      <div className="maaz-wrap maaz-about-grid">
        <div>
          <p className="maaz-eyebrow">06 / About</p>
          <h2 id="about-title">Built by Maaz. Improved with evidence.</h2>
        </div>
        <div className="maaz-about-copy">
          <p>
            Hi, I’m Maaz — an independent developer. MAAZ Projects is my own workshop: native code,
            careful testing, and tools I can explain and improve one function at a time.
          </p>
          <p>
            <strong>Based on Falcon.</strong> This project derives from Falcon by itarqos5 and contributors. It
            remains under the Apache License 2.0, and upstream copyright, license, attribution, and third-party
            notices are preserved.
          </p>
          <a href={UPSTREAM_REPO} target="_blank" rel="noreferrer">
            Upstream Falcon repository <span aria-hidden="true">↗</span>
          </a>
          <p className="maaz-disclaimer">
            MAAZ is an independent project and is not affiliated with Mojang or Microsoft. Minecraft is a
            trademark of Mojang Synergies AB.
          </p>
        </div>
      </div>
    </section>
  );
}

function Footer() {
  return (
    <footer className="maaz-footer">
      <div className="maaz-wrap maaz-footer-inner">
        <a className="maaz-brand" href="#top" aria-label="Back to MAAZ Projects top">
          <img src="./maaz-mark.svg" alt="" width="30" height="30" />
          <span>
            <strong>MAAZ</strong>
            <small>PROJECTS</small>
          </span>
        </a>
        <p>Native software, honest status, and evidence before claims.</p>
        <a href={MAAZ_PROFILE} target="_blank" rel="noreferrer">
          MaazisGood67 <span aria-hidden="true">↗</span>
        </a>
      </div>
    </footer>
  );
}

export default function MAAZApp() {
  return (
    <div className="maaz-page">
      <a className="maaz-skip" href="#maaz-main">
        Skip to content
      </a>
      <MAAZNav />
      <main id="maaz-main">
        <Hero />
        <DX10Status />
        <Projects />
        <Why />
        <Roadmap />
        <Downloads />
        <About />
      </main>
      <Footer />
    </div>
  );
}
