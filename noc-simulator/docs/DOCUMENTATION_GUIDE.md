# Documentation Guide

> **Navigation:** [README](../README.md) | [Main Page](MAINPAGE.md) | [Configuration](CONFIG.md) | [Routing Algorithms](COMPARISON.md) | [Output Logs](OUTPUT_LOGS.md) | [Visualization](VISUALIZATION.md)

Documentation is maintained as markdown files in the repository. The current hosting platform does not support GitHub Actions CI/CD or GitLab Pages, so docs are browsed directly from the repo.

To generate HTML docs locally, run `doxygen Doxyfile` from the project root and open `html/index.html`.

## Regenerating Locally

```bash
doxygen Doxyfile
```

Requires Doxygen and Graphviz (`dot`). On Windows: `start html\index.html`. On Linux/macOS: `xdg-open html/index.html`.

## Structure

| Section | Contents |
|---------|----------|
| **[Main Page](MAINPAGE.md)** | What the simulator does, how it works, quick start |
| **[Configuration](CONFIG.md)** | Full `config.txt` reference |
| **[Routing Algorithms](COMPARISON.md)** | Algorithm details, contention solvers, comparison table |
| **[Output Logs](OUTPUT_LOGS.md)** | Output file formats and metric definitions |
| **[Visualization](VISUALIZATION.md)** | Topology images, frame animation, heatmaps, comparison plots |

## Adding Pages

1. Create a `.md` file under `docs/` with a Doxygen anchor: `# Page Title {#my_anchor}`
2. Add a navigation bar at the top linking to the other docs pages
3. Link from other pages using standard markdown: `[Display Text](FILENAME.md)`
4. Regenerate HTML (optional): `doxygen Doxyfile`

The `DoxygenLayout.xml` controls the sidebar ordering in Doxygen HTML output. Doxygen picks up all `.md` files from the `docs/` directory automatically (configured via `INPUT` in `Doxyfile`).
