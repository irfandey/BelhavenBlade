# Third-party notices

## Vendored build/runtime dependencies

### nlohmann/json 3.12.0

Single-header JSON library by Niels Lohmann and contributors.

- Source: <https://github.com/nlohmann/json>
- Included file: `third_party/json.hpp`
- License: MIT
- Full notice: `third_party/json.LICENSE`

### cpp-httplib 0.26.0

Single-header HTTP library by yhirose and contributors.

- Source: <https://github.com/yhirose/cpp-httplib>
- Included file: `third_party/httplib.h`
- License: MIT
- Full notice: `third_party/httplib.LICENSE`

The C++ standard library, operating-system APIs, CMake, compilers, Python used by tests, and external security tools are separate environmental dependencies and are not vendored here. Their licenses remain with their respective distributions.

## External security tools

Adapter manifests invoke tools such as Nmap, curl, dig, WHOIS, WhatWeb, Nikto, and Nuclei, but this repository does not bundle those executables. Installing or using them is subject to their own licenses, documentation, network behavior, and authorization requirements.

## Inspiration and interoperability

ARTEX, Strix, HexStrike AI, and PentAGI informed architectural goals in the product specification. BelhavenBlade contains a clean-room implementation of the current vertical slice; no source trees from those projects are merged or bundled. Their names and marks belong to their respective owners.

## SBOM scope

`SBOM.spdx.json` covers the project and its two vendored source dependencies. It is not a complete transitive SBOM for a compiler toolchain, operating system, Docker base image, external security tool, or GitHub Action. Generate a deployment-specific SBOM when packaging those components.
