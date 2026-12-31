FROM debian:trixie-slim AS build

RUN apt-get update \
 && apt-get install -y --no-install-recommends clang lld libc6-dev libpq-dev libsecp256k1-dev ca-certificates curl \
 && rm -rf /var/lib/apt/lists/*

ARG BLOOD_VERSION=0.0.28
ARG BLOOD_SHA256=6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b
RUN curl -fsSL https://github.com/anomalyco/blood/releases/download/v${BLOOD_VERSION}/blood-${BLOOD_VERSION}-linux-x86_64.tar.gz -o /tmp/blood.tar.gz \
 && echo "${BLOOD_SHA256}  /tmp/blood.tar.gz" | sha256sum -c - \
 && mkdir /opt/blood \
 && tar xzf /tmp/blood.tar.gz -C /opt/blood \
 && rm /tmp/blood.tar.gz \
 && ln -s "$(find /opt/blood -name blood -type f -perm -u+x | head -n 1)" /usr/local/bin/blood

WORKDIR /app
COPY package.blood native.c ./
COPY src src
# By default Blood builds for recent CPUs only.
ENV BLOOD_CPU=generic
RUN blood check \
 && blood test \
 && blood build -o blood-nostr-relay

FROM debian:trixie-slim

LABEL org.opencontainers.image.source=https://github.com/mattn/blood-nostr-relay \
      org.opencontainers.image.description="A Nostr relay implemented in Blood" \
      org.opencontainers.image.licenses=MIT

RUN apt-get update \
 && apt-get install -y --no-install-recommends libpq5 libsecp256k1-2 ca-certificates \
 && rm -rf /var/lib/apt/lists/* \
 && useradd -r -U relay

COPY --from=build /app/blood-nostr-relay /app/blood-nostr-relay
COPY public /app/public

USER relay
WORKDIR /app
ENV PORT=8080 \
    WEB_ROOT=/app/public
EXPOSE 8080

# Set DATABASE_URL (postgres://user:pass@host:port/db).
CMD ["/app/blood-nostr-relay"]
