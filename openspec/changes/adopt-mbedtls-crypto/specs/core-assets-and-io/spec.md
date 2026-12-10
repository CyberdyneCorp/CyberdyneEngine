## ADDED Requirements

### Requirement: Package encryption authenticates before it is trusted
An encrypted package SHALL be sealed with authenticated encryption from `core/crypto`. Each package
SHALL be sealed under its own key, derived from the project key and a salt drawn from the CSPRNG for
that write, and no nonce SHALL repeat under a package key. Opening an encrypted package SHALL
authenticate its header before any table offset in the header is used, and SHALL refuse the package
as a permission failure when no key is given, the key is wrong, or the header was altered. Payload
frames SHALL be sealed one by one after compression, so a partial read opens only the frames it
reads, and a frame that does not authenticate SHALL fail as an integrity error. An encrypted
directory SHALL hide the asset ids the package holds. An encrypted entry SHALL NOT be memory-mapped.

#### Scenario: An encrypted package reads back with its key and is refused without it
- **WHEN** a package written with an encrypted directory and payload is opened with its key, with no
  key, and with another key
- **THEN** the first SHALL read every entry back byte for byte, and the other two SHALL fail to open

#### Scenario: Encryption follows compression
- **WHEN** a compressible entry is written compressed into an encrypted package
- **THEN** the stored payload SHALL be the compressed size plus one tag per frame, not the
  uncompressed size

#### Scenario: An altered frame is an integrity failure
- **WHEN** one byte of a sealed payload frame is changed and the entry is read
- **THEN** the read SHALL fail with an integrity error and the reader SHALL count it, and other
  entries SHALL still read
