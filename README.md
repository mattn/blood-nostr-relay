# blood-nostr-relay

A [Nostr](https://github.com/nostr-protocol/nostr) relay written in [Blood](https://github.com/anomalyco/blood).

- HTTP/1.1, WebSocket (RFC 6455) and the Nostr protocol written in Blood, with no packages beyond its standard library
- A single thread runs an epoll loop over every connection; output is queued per connection, so a slow client does not hold up the others
- BIP-340 Schnorr signature verification through [libsecp256k1](https://github.com/bitcoin-core/secp256k1)
- PostgreSQL storage through libpq
- The only C is `native.c`: thin wrappers over libsecp256k1 and libpq, the peer address and exit on SIGTERM

Blood is early pre-alpha, so treat this relay as an experiment.

## Supported NIPs

- NIP-01: Basic protocol (including replaceable, ephemeral and addressable events)
- NIP-09: Event deletion
- NIP-11: Relay information document
- NIP-17: Private direct messages (gift wraps are only served to their authenticated recipients)
- NIP-40: Expiration timestamp
- NIP-42: Authentication of clients to relays
- NIP-45: Event counts
- NIP-59: Gift wrap (only the recipients can read or delete them)
- NIP-70: Protected events (accepted only from their authenticated author)

## Running

```sh
docker compose up --build
```

The relay listens on port 8080. Configuration is done with environment variables:

| Variable | Default |
| --- | --- |
| `DATABASE_URL` | `postgres://postgres:postgres@localhost:5432/nostr` |
| `PORT` | `8080` |
| `WEB_ROOT` | `public` |
| `RELAY_NAME` | `blood-nostr-relay` |
| `RELAY_DESCRIPTION` | `A Nostr relay implemented in Blood` |
| `RELAY_PUBKEY` / `RELAY_CONTACT` / `RELAY_ICON` | (unset) |
| `RELAY_COUNTRIES` | `JP` (comma separated) |
| `RELAY_URL` | (unset; the AUTH `relay` tag is checked against the Host header) |

## Development

Requires Blood 0.0.28, Clang, libpq and libsecp256k1 (e.g. `apt install clang lld libpq-dev libsecp256k1-dev`).

```sh
blood check
blood test
blood build -o blood-nostr-relay
./blood-nostr-relay
```

## License

MIT

## Author

Yasuhiro Matsumoto (a.k.a. mattn)
