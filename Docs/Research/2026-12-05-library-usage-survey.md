# The most-used libraries in nine ecosystems, mapped to Core

Card #6367, criteria 11 and 12. This note asks one question: which
third-party libraries do programs in other languages use most, and is the job
each one does already in Core, a gap worth absorbing, or out of scope for
Core? It is research, not a ballot or an implementation. Each gap ends with a
proposed card for Main to mint. A card is minted only for a gap that Main or
the owner accepts.

## Method and sources

Each ecosystem publishes a different usage signal, so a number is only
compared with others in its own column. All figures were retrieved on
2026-12-05.

| Ecosystem | Signal | Source |
| --- | --- | --- |
| Python | Downloads over 30 days (dataset updated 2026-12-01) | [top-pypi-packages](https://hugovk.github.io/top-pypi-packages/), the PyPI BigQuery download log |
| JS/TS | Downloads from 2026-11-05 to 2026-12-04 | npm registry API, `https://api.npmjs.org/downloads/point/last-month/<names>` |
| Rust | Downloads over the last 90 days (crates.io "recent") | crates.io API, `https://crates.io/api/v1/crates?sort=downloads` and `/api/v1/crates/<name>` |
| Go | Modules that import the package | pkg.go.dev, the "Imported by" count on each package page |
| Java/Kotlin | Artifacts that depend on the default version | deps.dev API, `https://api.deps.dev/v3alpha/systems/maven/packages/<name>/versions/<v>:dependents` |
| C# | All-time downloads | NuGet search API, `https://azuresearch-usnc.nuget.org/query` |
| Swift | GitHub stars | GitHub REST API, `https://api.github.com/repos/<owner>/<repo>` |
| Ruby | All-time downloads | RubyGems API, `https://rubygems.org/api/v1/gems/<name>.json` and [rubygems.org/stats](https://rubygems.org/stats) |
| PHP | All-time installs | Packagist, `https://packagist.org/explore/popular.json` |

Limits of the evidence:

- Download counts are dominated by CI and transitive installs. `semver`
  leads the npm sample because nearly every tool depends on it, not because
  programs call it directly. A transitive count still measures how many
  builds need the job done.
- SwiftPM publishes no download or dependent counts, so the Swift column uses
  GitHub stars. Stars measure attention, not use.
- The Java column is weak. mvnrepository.com refused automated access, and
  deps.dev counts dependents of the newest default version only. Several
  artifacts returned no count (commons-lang3, JUnit 5, Mockito, Logback,
  the PostgreSQL JDBC driver, protobuf-java). The column is cited only where
  a number exists.
- The candidate set is each registry's top list (PyPI top 150, crates.io top
  100, Packagist top 100, NuGet top 100, RubyGems top 10) plus the libraries
  that do the same jobs in npm, Go, Maven, Swift and Ruby, looked up by name.
  A library absent from a top list was looked up only if it does a job that a
  top-list library in another ecosystem does.

**Reach** is the number of the nine ecosystems in which a library for the job
appears in this evidence. It ranks jobs, not libraries. Ties break on the
Python and npm counts, the two largest comparable samples.

## Usage evidence

Numbers are as retrieved. Units differ by column (see above).

| Job | Python (30 d) | npm (30 d) | Rust (90 d) | Go (importing modules) | Java (dependents) | C# (total) | Swift (stars) | Ruby (total) | PHP (total) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| HTTP client | requests 1,475,670,244; httpx 836,336,898 | undici 1,493,950,694; axios 631,283,737 | — | net/http 668,628 | okhttp 730 | — | Alamofire 42,395 | faraday 1,315,634,001 | guzzlehttp/guzzle 1,191,895,921 |
| JSON | (stdlib) | (built in) | serde_json (top 100) | encoding/json 610,316 | gson 1,410; jackson-databind 975 | Newtonsoft.Json 10,038,357,843; System.Text.Json 6,776,014,096 | SwiftyJSON 22,917 | json 1,457,124,959 | — |
| YAML | pyyaml 1,324,717,329 | js-yaml 1,724,367,926; yaml 1,399,668,125 | serde_yaml 104,041,960 | gopkg.in/yaml.v3 42,641 | snakeyaml 2,744 | — | Yams 1,277 | psych 264,673,671 | symfony/yaml 948,040,367 |
| TOML | tomlkit 603,687,589 | toml 165,732,253 | toml 364,494,177 | BurntSushi/toml 18,879 | — | — | — | — | — |
| CLI arguments | click 1,135,332,681; typer 310,502,266 | commander 3,301,110,938; yargs 1,666,483,545 | clap 319,787,044 | spf13/cobra 99,323; spf13/pflag 27,790 | picocli 1,704 | — | swift-argument-parser 3,822 | thor 1,203,206,394 | symfony/console 1,296,952,449 |
| Logging and spans | (stdlib) | debug 4,122,553,451; pino 345,419,549 | tracing 319,516,320 | log/slog 52,538; logrus 69,229; zap 46,751 | slf4j-api 1,710 | Serilog 3,720,839,547 | swift-log 4,064 | — | monolog/monolog 1,151,226,816 |
| Dates and time zones | python-dateutil 1,225,542,934; tzdata 733,952,532; pytz 478,481,339 | date-fns 527,453,723; dayjs 490,295,979 | chrono 275,507,727 | — | joda-time 1,161 | — | — | tzinfo 1,376,333,434 | nesbot/carbon 815,852,388 |
| UUID and ids | — | uuid 1,696,289,064; nanoid 1,674,024,668 | uuid 299,534,954 | google/uuid 93,657 | — | — | — | — | ramsey/uuid 870,269,810 |
| Regex | regex 409,671,632 | — | regex 376,153,369 | — | — | — | — | — | — |
| Crypto and password hashing | cryptography 1,361,212,430 | bcryptjs 85,345,071; bcrypt 36,029,598 | sha2 457,007,939; argon2 37,148,885 | x/crypto/bcrypt 46,091 | — | — | swift-crypto 1,746 | bcrypt 436,502,514 | — |
| JWT | pyjwt 752,328,611 | jsonwebtoken 358,509,133 | jsonwebtoken 85,572,620 | golang-jwt/jwt/v5 19,155 | jjwt-api 1,059 | — | — | jwt 854,277,346 | — |
| Validation | pydantic 1,203,961,519 | zod 1,980,145,875; joi 145,122,483 | — | go-playground/validator 22,871 | — | FluentValidation 1,173,871,550 | — | — | — |
| JSON Schema validation | jsonschema 678,388,946 | ajv 2,306,672,092 | — | — | — | — | — | — | — |
| Test runners | pytest 1,007,568,887 | vitest 813,748,897; jest 265,406,790 | — | testify/assert 11,085 | junit 12,815 | xunit 1,178,730,535 | Nimble 4,834 | rspec-core 1,241,056,409 | phpunit/phpunit 1,078,840,912 |
| Templates | jinja2 702,414,073 | ejs 264,769,095; handlebars 245,312,446 | handlebars 20,017,345 | — | — | — | — | — | — |
| CSV | (stdlib) | csv-parse 124,204,167; papaparse 112,290,433 | csv 73,161,412 | — | commons-csv 1,849 | CsvHelper 751,821,903 | — | csv 236,477,415 | — |
| XML | lxml 437,957,203; defusedxml 296,092,837 | fast-xml-parser 492,398,807; xml2js 277,110,642 | quick-xml 207,888,337 | — | — | — | — | builder 970,508,077 | — |
| Compression and archives | (stdlib) | pako 842,184,736; tar 519,595,092; jszip 317,408,332 | flate2 274,387,092; zip 120,528,786 | klauspost/compress/zstd 3,691 | commons-compress 11,404 | — | — | — | — |
| Terminal colors | rich 588,377,806; colorama 293,063,818 | chalk 2,792,064,540; picocolors 1,497,327,671 | colored 58,118,136; crossterm 64,865,109 | fatih/color 23,908 | — | — | — | — | — |
| Glob and file walk | pathspec 634,532,780 | minimatch 4,273,624,514; glob 2,347,646,421 | glob 196,333,855; walkdir 239,538,970 | — | — | — | — | — | symfony/finder 1,198,688,250 |
| File watching | watchfiles 387,353,775 | chokidar 1,231,756,814 | notify 68,282,689 | fsnotify 15,530 | — | — | — | — | — |
| Platform directories | platformdirs 670,447,798 | — | dirs 126,723,274 | — | — | — | — | — | — |
| Child processes | — | cross-spawn 1,552,710,403; execa 1,024,120,204 | — | — | — | — | — | — | symfony/process 1,169,667,715 |
| Retry and backoff | tenacity 423,650,343 | — | — | cenkalti/backoff 2,767 | resilience4j-retry 561 | Polly 1,846,558,163 | — | — | — |
| WebSockets | websockets 550,779,062 | ws 1,806,846,722 | — | gorilla/websocket 36,405 | — | — | — | — | — |
| Web servers and routing | fastapi 556,012,846; starlette 721,341,273 | express 883,644,255; path-to-regexp 1,417,028,002 | — | gin 80,811; gorilla/mux 65,201 | — | — | vapor 26,229 | rack 1,407,419,539 | symfony/routing 963,290,323 |
| Images | pillow 714,619,152 | sharp 721,336,540 | image 97,591,430 | — | — | — | Kingfisher 24,417 | — | — |
| Arrays and data frames | numpy 1,152,163,457; pandas 714,859,920; pyarrow 415,344,057 | — | — | — | — | — | — | — | — |
| Embedded SQL | — | better-sqlite3 73,162,997 | rusqlite 75,832,491 | mattn/go-sqlite3 22,593 | sqlite-jdbc 48 | — | GRDB.swift 8,768 | — | — |
| PostgreSQL client | psycopg2-binary 234,117,762 | pg 443,561,286 | sqlx 66,911,445 | lib/pq 47,675; pgx/v5 12,108 | — | Npgsql 1,164,422,179 | — | pg 496,348,972 | — |
| Protobuf and gRPC | protobuf 787,934,693; grpcio 379,956,884 | protobufjs 559,581,396 | prost 197,633,435; tonic 126,888,622 | grpc 87,092; protobuf/proto 23,079 | — | Google.Protobuf 1,657,175,435; Grpc.Net.Client 1,023,204,585 | swift-protobuf 4,977 | — | — |
| HTML parsing and selectors | lxml 437,957,203; beautifulsoup4 323,350,250 | jsdom 698,785,836; cheerio 156,265,170 | — | goquery 12,160 | jsoup 60 | — | — | nokogiri 1,315,820,582 | symfony/css-selector (top 100) |
| LRU and TTL caches | cachetools 292,297,968 | lru-cache 3,499,649,414 | lru 151,599,371 | hashicorp/golang-lru/v2 1,365 | caffeine 1,156 | System.Runtime.Caching (top 100) | — | — | — |
| `.env` files | python-dotenv 768,887,110 | dotenv 1,204,002,450 | dotenvy 77,087,309 | joho/godotenv 51,496 | — | — | — | dotenv 581,002,390 | vlucas/phpdotenv 750,531,070 |
| Redis client | redis 252,908,664 | ioredis 191,421,792 | redis 41,567,911 | redis/go-redis/v9 16,692 | — | StackExchange.Redis 1,380,484,560 | — | redis 605,226,598 | — |
| Markdown | markdown-it-py 613,819,926 | marked 578,330,633; markdown-it 176,672,272 | pulldown-cmark 84,993,387 | — | — | — | — | — | league/commonmark 542,114,198 |
| Version ranges (semver) | packaging 1,960,895,939 | semver 5,176,652,529 | semver 333,419,386 | — | — | — | — | — | — |
| Text diff | — | diff 847,832,049 | similar 84,088,574 | — | — | — | — | — | sebastian/diff 1,070,452,650 |
| Legacy charsets | charset-normalizer 1,527,784,869 | iconv-lite 1,892,812,003 | — | x/text/encoding 3,884 | — | — | — | — | — |
| Metrics export | opentelemetry-api 735,312,907 | — | — | prometheus/client_golang 38,448 | — | OpenTelemetry 848,427,522 | — | — | — |
| Progress bars | tqdm 502,089,808 | progress 346,671,042; cli-progress 65,832,840 | indicatif 59,288,109 | — | — | — | — | — | — |
| Rate limiting | — | — | governor 25,912,887 | x/time/rate 13,253 | — | — | — | — | — |
| Spreadsheets (xlsx) | openpyxl 374,304,656 | — | — | — | — | — | — | — | — |
| Cloud vendor SDKs | boto3 (top of PyPI) | — | — | — | — | Azure.Core 5,038,685,592; AWSSDK.Core 2,263,189,794 | — | aws-sdk-core 1,809,518,593 | — |
| Dependency injection | — | — | — | — | — | Microsoft.Extensions.DependencyInjection 8,718,022,146 | — | — | psr/container (top 100) |
| Mocking | — | sinon 56,249,637 | — | golang/mock 12,546 | — | Moq 1,340,330,879 | — | — | — |
| Language compatibility shims | typing-extensions, six (top 30) | tslib 2,872,644,403 | — | — | lombok 3,287 | — | — | — | symfony/polyfill-* (top 20) |

## Mapping to Core

### Already in Core

Each row names the Core surface that does the job.

| Job | Core evidence |
| --- | --- |
| HTTP client | `core.http.client` `get`, `post`, `request`, `send` (Core/HTTP/Client.jet), HTTP/1.1 and HTTP/2 |
| JSON | `core.encoding.json` `parse`, `decode`, `to_string`, `diff`, `patch` (Core/Encoding/JSON.jet) |
| YAML, TOML, CSV, XML, MsgPack, CBOR, BSON, INI, plist | Core/Encoding/YAML.jet, TOML.jet, CSV.jet, XML.jet, MsgPack.jet, CBOR.jet, BSON.jet, Ini.jet, Plist.jet |
| CLI arguments | `core.args` (Core/Args/Args.jet) and `core.cli` (Core/CLI/CLI.jet) |
| Logging and spans | `core.log` levels with `fields: ...LogField`, `span`, `counter` fields (Core/Log/Log.jet) |
| Dates and time zones | `core.time` (Core/Time/Time.jet, Calendar.jet) with the bundled tz database (Core/Time/Tzdb) |
| UUID | `core.crypto.uuid` `v4`, `v7`, `uuid5` (Core/Crypto/UUID.jet) |
| Regex | `core.regex` (Core/Regex/Regex.jet) |
| Crypto and password hashing | `core.crypto` `password_hash`, `password_verify` (Core/Crypto/Crypto.jet); `argon2id` (Core/Crypto/Expert.jet); X.509, RSA, ECDSA, AEAD |
| JWT | `core.auth` `verify_jwt` (Core/Auth/Auth.jet) |
| Validation | `core.predicate` rules with `json_schema_object` export (Core/Predicate/Predicate.jet); typed decoding through `Codable` (Core/Encoding/Codable.jet) |
| Test runners | `#Test` items, `jet test`, `core.testing` (Core/Testing/Testing.jet) |
| Templates | `core.text.template` `parse_html`, `parse_text` (Core/Text/Template.jet) |
| Compression and archives | `core.compress` gzip and zstd (Core/Compress), zlib (Core/Encoding/Zlib.jet), zip and tar (Core/Archive/Archive.jet) |
| Terminal colors | `core.term` `style` (Core/Term/Term.jet); `core.tui` `style_*`, `color_ansi16/256/rgb` (Core/TUI/TUI.jet) |
| Glob and file walk | `core.files` `glob`, `glob_match` (Core/Files/Files.jet); `match_glob` (Core/Files/Path.jet) |
| File watching | `core.watcher` `files` (Core/Watcher/Watcher.jet) |
| Platform directories | `core.sys` `home_dir`, `cache_dir`, `config_dir`, `data_dir` (Core/Sys/Sys.jet) |
| Child processes | `core.process` (Core/Process/Process.jet) with the checked `Sh{cmd …}` shell form |
| Retry and backoff | `core.retry` `retry_run` (Core/Retry/Retry.jet) |
| WebSockets | `core.net.ws` `connect`, `connect_secure`, `upgrade` (Core/Net/Ws.jet) |
| Web servers and routing | `core.http.server` (Core/HTTP/Server.jet), `core.web` router (Core/Web/Router.jet) |
| Images | `core.image` `inspect`, `decode`, `encode`, `resize` (Core/Image/Image.jet) |
| Arrays and data frames | `core.data` `query`, `pivot_sum`, loaders, Arrow and Parquet (Core/Data); `core.compute` tensors (Core/Compute/Compute.jet); `core.math.stats` (Core/Math/Stats.jet) |
| Embedded SQL | `core.db` `open`, `open_memory` over the embedded engine (Core/DB/DB.jet, Core/DB/Engine) |
| Humanized numbers | `core.text.fmt` `bytes`, `ordinal`, `plural`, `duration` (Core/Text/Fmt.jet) |
| Cron expressions | `parse_cron` (Core/App/Syntax/Cron.jet) |
| JMESPath | Core/Data/JMESPath.jet |
| MIME types | `core.net.mime` `parse`, `from_extension`, `extension` (Core/Net/MIME.jet) |

Two rows are partial, and the gaps below name what is missing: `core.term`
`progress(label)` shows a label but no fraction or rate, and `core.text`
decodes UTF-8 and Latin-1 (`decode_latin1`) but no other legacy charset.
Mail parsing has its own placement note,
[2026-12-05-mail-and-mime-parsing.md](2026-12-05-mail-and-mime-parsing.md),
which this survey does not repeat. Its usage evidence here is
symfony/mailer (528,580,086) and egulias/email-validator (857,864,694).

### Gaps worth absorbing, ranked by reach

| Rank | Job | Reach | Proposed Core surface | Nearest Core today |
| --- | --- | --- | --- | --- |
| 1 | PostgreSQL client | 6 | `core.db.postgres.connect(url, *, tls: …)` returning the `Store` and `Query` surface `core.db.open` returns, so a program moves between the embedded engine and a server without rewriting its queries | `core.db` (embedded engine only) |
| 2 | Protobuf codec | 6 | `core.encoding.protobuf` `encode`/`decode` through `Codable`, with message types generated from `.proto` files by a build step | `Codable`, the CBOR and MsgPack codecs |
| 3 | HTML parsing and CSS selectors | 6 | `core.text.html.parse(text) -> HTMLDocument` (the WHATWG tree builder) and `document.select("css")` | `core.text.html` escapes and strips tags only |
| 4 | LRU and TTL caches | 6 | `Cache<K, V>.new(capacity, *, ttl: Duration?{None})` in `core.collections` | `ExpiringValue` (Core/Time/Time.jet) holds one value |
| 5 | `.env` files | 6 | the primitive `sys.parse_env_file(text) -> [EnvEntry] EnvFileError!` and the wrapper `sys.load_env_file(path, *, existing: EnvOverride{.Keep})` | `core.sys` `get`/`set` |
| 6 | Redis client | 6 | `core.net.redis` RESP3 client: `connect`, typed commands, pipelines, pub/sub | none |
| 7 | Markdown | 4 | `core.text.markdown` CommonMark plus GFM tables: `parse` to a tree, `to_html` | none |
| 8 | Version ranges (semver) | 3 | `core.package.version` `parse`, compare, and range matching, which Jetpack's package model then reuses | Jetpack PackageModel only, not public in Core |
| 9 | Text diff | 3 | `core.text.diff(before, after, *, unit: DiffUnit{.Line})` (Myers) and a unified-diff renderer | `core.encoding.json` `diff` (JSON only) |
| 10 | Legacy charsets | 3 | `text.decode(bytes, charset: Charset)` covering the WHATWG Encoding Standard labels | `decode_latin1` |
| 11 | Metrics export | 3 | counters, gauges and histograms beside `core.log` spans, with an OTLP exporter | `core.log` `span`, `counter` fields |
| 12 | Progress bars | 3 | `term.progress(label, *, total: Int?{None})` returning a handle with `advance`, rate and ETA | `term.progress(label)` |
| 13 | Rate limiting | 2 | `core.time.RateLimiter.new(rate, *, burst:)` token bucket with `wait` and `try_take` | `core.retry` (backoff, not admission) |
| 14 | JSON Schema validation | 2 | `core.encoding.json.schema` `compile` and `validate` for a third-party schema document | `json_schema_object` export only |

Two of these may belong in a package rather than Core: the Redis client (one
vendor's protocol) and gRPC on top of the protobuf codec. They are kept as
gaps because six ecosystems carry them among their most-used libraries, and
the owner decides placement when the card is minted.

### Out of scope for Core

| Job | Reason |
| --- | --- |
| Cloud vendor SDKs (boto3, Azure.Core, AWSSDK, aws-sdk-core) | Generated from each vendor's service models and versioned with the vendor. Core gives them HTTP, TLS, JSON and signing primitives. |
| Dependency injection containers | Jet's effects and providers (Core/Effects/Providers.jet) inject capabilities at the call boundary, with no runtime container. |
| Mocking libraries | A test swaps a service through `#Context` with the pure fakes that Core/Effects/Providers.jet ships, instead of patching an object. |
| Language compatibility shims (typing-extensions, six, tslib, polyfills, Lombok) | They backport language features to older runtimes. Jet ships its language and Core together. |
| Spreadsheets (xlsx) | Only one ecosystem (Python's openpyxl) shows reach in this evidence. Revisit if another ecosystem's evidence appears. |
| Packaging, linting and formatting tools (pip, setuptools, eslint, prettier, ruff) | Toolchain jobs that `jet` and Jetpack own, not library surface. |

## Proposed cards

One card per gap in rank order. Each criterion's proof is a cases fixture
that runs the surface. Main mints the accepted ones; none is implemented by
this survey.

1. **PostgreSQL client in `core.db`.** Criterion: `core.db.postgres.connect`
   speaks the PostgreSQL wire protocol v3 over TLS, with SCRAM-SHA-256
   authentication. It returns the same `Store` and `Query` surface as
   `core.db.open`, and a fixture runs the same query against both.
2. **Protobuf codec.** Criterion: `core.encoding.protobuf` encodes and
   decodes proto3 messages through `Codable`, and a build step generates Jet
   types from a `.proto` file. gRPC over `core.http` H2 is a follow-on card
   once the owner rules on placement.
3. **HTML parse and select.** Criterion: `core.text.html.parse` passes the
   html5lib tree-construction tests the fixture names, and `select` supports
   CSS Selectors Level 3.
4. **`Cache<K, V>`.** Criterion: capacity eviction (LRU) and an optional TTL
   as a label-only option, with a fixture that shows eviction order and
   expiry under an injected clock.
5. **`.env` files.** Criterion: the `parse_env_file` primitive and the
   `load_env_file` wrapper, with typed errors that name the line, and a
   fixture that covers quoting, `export` and duplicate keys.
6. **Redis client.** Criterion: a RESP3 client with pipelining and pub/sub,
   with a fixture against a local server (`requires: tool:redis-server`).
   The owner first rules whether it is Core or a package.
7. **Markdown.** Criterion: `core.text.markdown` passes the CommonMark spec
   examples the fixture names, plus GFM tables, and renders HTML that is
   escaped by default.
8. **Version ranges.** Criterion: `core.package.version` parses and compares
   versions and matches ranges, and Jetpack's package model calls it in
   place of its own copy.
9. **Text diff.** Criterion: line and character Myers diff, with a unified
   rendering that the test kit's snapshot mismatch output reuses.
10. **Legacy charsets.** Criterion: `text.decode` and `text.encode` cover the
    WHATWG Encoding Standard labels, with a fixture on its test vectors.
11. **Metrics export.** Criterion: counters, gauges and histograms in
    `core.log`, exported as OTLP over HTTP, with a fixture against a captured
    collector request.
12. **Determinate progress.** Criterion: `term.progress` takes a label-only
    `total` and returns a handle that reports the fraction, rate and ETA. It
    falls back to plain lines when stdout is not a terminal.
13. **Rate limiter.** Criterion: a token bucket with `wait` and `try_take`
    under an injected clock.
14. **JSON Schema validation.** Criterion: compile and validate draft
    2020-12 schemas, passing the JSON-Schema-Test-Suite cases the fixture
    names.
