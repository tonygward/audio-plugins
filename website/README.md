# Songsmith Plugins public website

The public home page for the Songsmith Plugins family. It is one static page with no build step: `index.html` plus the editor screenshots in `images/`. Open `index.html` in a browser to see it.

It is separate from the invite-only beta portal ([WEB-01](../shared/prompts/WEB-01-private-beta-portal.md)), which lives in its own repository.

## What is on the page

- **Top:** the headline, the download buttons, and a live Songsmith EQ graph. Moving the pointer across the graph moves band 2, and the readout shows the frequency and the nearest note, as the real EQ does. With reduced motion switched on, the graph is still.
- **The plugins:** one section for each plugin, in its own accent colour, with a real editor screenshot.
- **Our approach:** plain words, guidance that says when to do nothing, sessions that keep working, and editors that stay sharp at any size.
- **Install:** three steps and the Windows and macOS download buttons.

## Keeping it up to date

- **Version and date** are written in the page (search for `0.5.87`). Update them when a release goes out.
- **Download buttons** go to the GitHub releases page (`releases/latest`), which only works while this repository is public.
- **Screenshots** are copies of the plugin screenshots:

  | Website file | Copied from |
  |---|---|
  | `images/eq.png` | `eq/docs/images/songsmith-eq-frequency-guide-example.png` |
  | `images/compressor.png` | `compressor/docs/images/comp-01/compressor.png` |
  | `images/analog-compressor.png` | `analog-compressor/docs/images/editor-ignore-below-slider.png` |
  | `images/maximiser.png` | `docs/screenshots/sui-12-footer-maximiser-after.png` |

  Replace them when an editor changes, so the page never shows an old interface.
- **Wording** follows the same rules as the plugins (see `CLAUDE.md`): plain words, no abbreviations, British spelling, and no hardware or other companies' product names in descriptions.
- **Colours** are the shared plugin neutrals and accent colours from [the style guide](../docs/style-guide.md). The logo mark is drawn as a vector in the page.

## Builds and releases

Changes under `website/` don't build any plugin and never trigger a release: the `website/` folder is excluded from the build workflow's source-change check, and it isn't in the push paths that start a build or a version bump.

Hosting isn't set up yet. The folder can be served as-is by any static host (for example GitHub Pages or Cloudflare Pages).
