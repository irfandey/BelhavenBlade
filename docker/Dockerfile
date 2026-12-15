FROM kalilinux/kali-rolling

LABEL org.opencontainers.image.title="BelhavenBlade curated Kali tools" \
      org.opencontainers.image.version="0.1.0" \
      org.opencontainers.image.description="Curated external tools for explicitly routed BelhavenBlade adapters"

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
       curl dnsutils nikto nmap nuclei whatweb whois \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --create-home --shell /bin/bash blade

USER blade
WORKDIR /home/blade
CMD ["/bin/bash"]
