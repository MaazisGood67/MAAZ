# MAAZ Projects website

An original Vite + React + TypeScript portfolio for MAAZ Projects. The default route is the MAAZ homepage; `/maazx.html` is the detailed DX10 and launcher status page.

```bash
npm ci
npm run dev
npm run build
npm run preview
```

`npm run build` type-checks the site and writes both pages to `dist/`.

## Structure

- `src/MAAZApp.tsx`: original MAAZ Projects homepage, project shelf, evidence status, roadmap, downloads boundary, and about section.
- `src/MaazXApp.tsx`: detailed compatibility and implementation status page.
- `src/data.ts`: repository links and inherited upstream benchmark data. The MAAZ homepage does not reuse Falcon performance claims.
- `src/styles.css`: shared styles plus the original MAAZ graphite, lime, and cyan design system.
- `public/maaz-mark.svg`: original angular MAAZ mark.
- `public/maaz-card.svg`: social card asset for a future absolute deployment URL.
- `src/components/reactbits/`: inherited React Bits components used by the upstream page.
- `vercel.json`: optional Vercel build and security-header settings.

## Public hosting route

The site is prepared for GitHub Pages from the public `MaazisGood67/MAAZ` repository. The Pages workflow builds `website/` and deploys `website/dist/` with relative asset paths, so the project-site URL is:

`https://maazisgood67.github.io/MAAZ/`

GitHub Pages is free for public repositories on GitHub Free. The hosted site stays available when the local laptop or Vite preview is off; a local `npm run preview` is only for checking a build on that machine.

A shorter custom domain is optional and is not included in the free route. Buy or renew one yearly if desired, point it at GitHub Pages, and keep the renewal active. No provider is being represented as guaranteeing a lifetime free custom domain. A free `is-a.dev` developer subdomain is another possible route, but it requires separate DNS setup and approval.

Cloudflare Pages and Vercel are alternatives if a different provider is preferred. Custom-domain support does not make the domain registration itself free.

## Credit and boundaries

MAAZ is an independent project based on Falcon by itarqos5 and contributors. The Apache-2.0 license, upstream attribution, third-party notices, and Mojang/Microsoft non-affiliation statement remain applicable. MAAZ is not affiliated with Mojang or Microsoft; Minecraft is a trademark of Mojang Synergies AB.
