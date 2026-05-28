# TaskQueue

A distributed task queue system built from scratch in C++ and TypeScript, with a custom LSM-tree storage engine built in C++ replacing SQLite. Jobs are submitted via a REST API, persisted to a hand-rolled key-value store, and processed by a multi-threaded C++ worker daemon — with cooperative cancellation, exponential backoff retries, job timeouts, structured logging, and a full test suite.

---

## Architecture

```
┌─────────────────┐         HTTP          ┌──────────────────┐
│   Client        │ ──────────────────▶  │  TypeScript API   │
│  (curl/app)     │                       │  Express + Node  │
└─────────────────┘                       └────────┬─────────┘
                                                   │
                                              TCP (port 9000)
                                          JSON envelope protocol
                                                   │
                                          ┌────────▼─────────┐
                                          │   C++ Daemon     │
                                          │                  │
                                          │  ┌─────────────┐ │
                                          │  │  TCP Server │ │
                                          │  └──────┬──────┘ │
                                          │         │        │
                                          │  ┌──────▼──────┐ │
                                          │  │  Dispatcher │ │
                                          │  └──────┬──────┘ │
                                          │         │        │
                                          │  ┌──────▼──────┐ │
                                          │  │ Thread Pool │ │
                                          │  │ (N workers) │ │
                                          │  └──────┬──────┘ │
                                          │         │        │
                                          │  ┌──────▼──────┐ │
                                          │  │ IJobStorage │ │
                                          │  │  (LSMStore) │ │
                                          │  └─────────────┘ │
                                          └──────────────────┘
```

The TypeScript API is a thin gateway — it accepts HTTP requests and forwards them to the C++ daemon over a persistent TCP connection pool. All business logic, job scheduling, and persistence live in the C++ daemon.

---

## LSM-Tree Storage Engine

The storage backend is a purpose-built LSM-tree key-value store implemented from scratch in C++, plugged into the daemon via the `IJobStorage` interface as a drop-in replacement for SQLite.

```
Write path:
  put(key, value)
      │
      ├─ 1. Append to WAL (disk, batched flush)
      └─ 2. Insert into MemTable (skip list)
                  │
                  │  when full (~5MB)
                  ▼
           SSTableWriter → immutable .sst file
                  │
                  │  background
                  ▼
             Compactor (k-way merge)

Read path:
  get(key)
      │
      ├─ 1. MemTable (most recent writes)
      └─ 2. SSTableReaders newest → oldest  (cached in memory)
                  │
                  ├─ Bloom filter: "definitely not here" → skip
                  └─ Index lookup: binary search → seek → read
```

### Components

**MemTable** — in-memory write buffer implemented as a probabilistic skip list. O(log n) average insert and lookup. Tombstone-based deletion — `remove()` inserts a tombstone entry rather than modifying existing nodes, preserving append-only semantics. Uses `p=0.25`, `max_level=16` — the same parameters as LevelDB.

**SSTable format** — immutable sorted files. Binary layout:
```
[ Entries: key_len(4) | key | val_len(4) | val | tombstone(1) ]
[ Index:   key_len(4) | key | offset(8)  ]
[ Bloom filter bytes ]
[ Footer (512 bytes, fixed-size): ]  ← seekable at file_size - 512
    min_key[128], max_key[128]
    index_offset(8), entry_count(4)
    bloom_offset(8), bloom_size(8), padding[228]
```
`static_assert(sizeof(Footer) == 512)` enforces the layout at compile time.

**Bloom filter** — probabilistic membership test using double hashing to simulate K independent hash functions from two base hashes: `g(i, key) = (h1 + i*h2) % M`. Parameters: M=10 bits/key, K=7 — targeting ~1% false positive rate. Serialised into the SSTable file so it survives restarts without rescanning entries.

**Compactor** — k-way merge using `std::priority_queue<HeapEntry>`. Entries ordered by key ascending, with SSTable index as tiebreaker (higher = newer = wins). Tombstones dropped from output once all older versions are eliminated.

**WAL** — append-only crash recovery log. Every write is appended before the MemTable is updated. Batched flush every N writes (configurable via `walBatchSize`) rather than per-write fsync — this was the key performance improvement over the synchronous approach. Replayed into a fresh MemTable on startup. Truncated after each successful SSTable flush.

**SSTableReader cache** — `LSMStore` maintains a `vector<shared_ptr<SSTableReader>>` keeping each SSTable's index and Bloom filter loaded in memory. On flush, a single new reader is pushed to the cache in O(1) rather than rebuilding. This eliminates repeated index loads from disk on every `get_job` call — the primary read path optimisation.

**LsmStorage** — implements `IJobStorage`, translating `Job` structs to/from JSON strings stored in the LSM engine. Job ID is the key; the full job serialised as JSON is the value.

---

## Features

- **Multi-threaded worker pool** — configurable number of worker threads processing jobs concurrently
- **Priority queue** — higher priority jobs processed first using a thread-safe `std::priority_queue`
- **LSM-tree persistence** — custom storage engine with MemTable, SSTables, compaction, Bloom filters, and WAL
- **Cached SSTableReaders** — index and Bloom filter for each SSTable kept in memory, eliminating per-read disk I/O
- **Exponential backoff retries** — failed jobs retry with `2^n` second delays up to `max_retries`
- **Cooperative job cancellation** — handlers receive a cancel token and exit cleanly on timeout or revoke
- **Job timeouts** — jobs exceeding the configured timeout are signalled to stop and marked `TIMEOUT`
- **TCP connection pool** — TypeScript API maintains a pool of persistent connections to the C++ daemon
- **Structured logging** — custom thread-safe logger with levels (DEBUG/INFO/WARN/ERROR/CRITICAL) and file output
- **JSON config file** — all runtime parameters configurable without recompiling
- **REST API** — submit, query, list, and cancel jobs over HTTP
- **Metrics endpoint** — real-time job counts by status
- **Test suite** — 62 unit and integration tests via Google Test across both components

---

## Tech Stack

| Component | Technology |
|---|---|
| Worker daemon | C++20 |
| Storage engine | Custom LSM-tree (C++20) |
| JSON parsing | nlohmann/json (header-only) |
| Networking | Winsock2 (TCP) |
| REST API | TypeScript + Express |
| Testing | Google Test (gtest) |
| HTTP client (benchmark) | Python + aiohttp |

---

## Project Structure

```
taskqueue/
├── taskqueue/
│   └── src/
│       ├── core/
│       │   ├── Job.h                    # Job struct and JobStatus enum
│       │   ├── Queue.h/.cpp             # Thread-safe priority queue
│       │   ├── Dispatcher.h/.cpp        # Maps job types to handler functions
│       │   ├── ThreadPool.h/.cpp        # Worker thread management
│       │   ├── TcpServer.h/.cpp         # Winsock TCP server
│       │   ├── IJobStorage.h            # Abstract storage interface
│       │   └── LsmStorage.h/.cpp        # LSM-tree IJobStorage implementation
│       ├── handlers/
│       │   └── DummyHandler.h/.cpp      # Example job handler
│       └── utils/
│           ├── Utils.h/.cpp             # ID generation, timestamps
│           ├── Logger.h/.cpp            # Thread-safe structured logger
│           └── Config.h/.cpp            # JSON config file reader
│   └── tests/
│       ├── TestQueue.cpp                # Queue unit tests
│       ├── TestDispatcher.cpp           # Dispatcher unit tests
│       ├── TestLsmStorage.cpp           # LsmStorage unit tests
|       └── TestLsmStorageIntegraion.cpp # LsmStorage integration test
├── lsm-store/
│   └── src/
│       ├── MemTable.h/.cpp              # Skip list write buffer
│       ├── SSTableWriter.h/.cpp         # Binary SSTable serialisation
│       ├── SSTableReader.h/.cpp         # Index + bloom load, binary search
│       ├── Footer.h                     # Fixed-size footer with static_assert
│       ├── BloomFilter.h/.cpp           # Double-hashing bloom filter
│       ├── Compactor.h/.cpp             # k-way merge compaction
│       ├── WAL.h/.cpp                   # Write-ahead log, replay, truncate
│       ├── LSMStore.h/.cpp              # Top-level coordinator
│       └── LookupResult.h               # Shared three-state variant type
│   └── tests/
│       ├── TestMemTable.cpp             # Skip list unit tests
│       ├── TestSSTable.cpp              # Writer/reader round-trip tests
│       ├── TestCompactor.cpp            # Merge and tombstone tests
│       └── TestLSMStore.cpp             # End-to-end storage tests
├── taskqueue-api/
│   └── src/
│       ├── index.ts                     # Express app entry point
│       ├── routes/jobs.ts               # REST endpoints
│       └── protocol/client.ts           # TCP connection pool + protocol
├── benchmark.py                         # Async benchmark script (writes + reads)
├── config.json                          # Runtime configuration
├── CMakeLists.txt                       # Builds both C++ targets and tests
└── taskqueue.cpp                        # Main entry point
```

---

## Getting Started

### Prerequisites

- Visual Studio 2022 with C++20 support
- CMake 3.14+
- Node.js 18+
- Python 3.8+ with `aiohttp` (`pip install aiohttp`)

### Build & Run

**1. Build the C++ targets**

Open the repository in Visual Studio, select `x64-Release`, and build (`Ctrl+Shift+B`). This builds `taskqueue.exe`, `taskqueue-tests.exe`, and `lsm-store-tests.exe`.

**2. Create a config file**

Create `config.json` next to `taskqueue.exe`:

```json
{
    "port": 9000,
    "threadCount": 4,
    "jobTimeoutSeconds": 30,
    "dataDir": "./jobs-data",
    "walBatchSize": 32,
    "logFile": "daemon.log",
    "logLevel": "INFO"
}
```

**3. Start the daemon**

```bash
./taskqueue.exe
```

**4. Start the TypeScript API**

```bash
cd taskqueue-api
npm install
npm run dev
```

---

## Running Tests

From the build output directory:

```bash
taskqueue-tests.exe     # 37 tests: Queue, Dispatcher, LsmStorage, Integration
lsm-store-tests.exe     # 25 tests: MemTable, SSTable, Compactor, LSMStore
```

### Test Coverage

| Suite | Tests | What it covers |
|---|---|---|
| QueueTest | 4 | Push/pop, priority ordering, shutdown unblocking, is_empty |
| DispatcherTest | 3 | Known handler dispatch, unknown handler throws, re-registration |
| LsmStorageTest | 15 | Add, get, update, delete, load pending, metrics, persistence, concurrency |
| LsmIntegrationTest | 15 | Concurrent operations, large volumes, state transitions, stress tests |
| MemTableTest | 7 | Put/get, tombstones, overwrite, flush order, size tracking |
| SSTableTest | 6 | Write/read round-trip, bloom filter, tombstone preservation, read_all |
| CompactorTest | 5 | Newest-wins, tombstone elimination, key survival, sorted output |
| LSMStoreTest | 7 | Put/get/remove, flush, persistence, tombstone blocks stale SSTable value |

---

## API Reference

### Submit a Job
```
POST /jobs
Content-Type: application/json

{ "type": "dummy", "payload": "{}", "priority": 1 }

Response: { "success": true, "data": { "id": "1778945954642-8074" } }
```

### Get Job Status
```
GET /jobs/:id

Response: {
  "id": "...", "type": "dummy", "status": "SUCCESS",
  "created_at": 1778945954642, "updated_at": 1778945954891
}
```

### List Pending Jobs
```
GET /jobs
```

### Cancel a Job
```
DELETE /jobs/:id
```

### Metrics
```
GET /metrics

Response: { "SUCCESS": 1000, "PENDING": 12, "FAILURE": 3 }
```

### Health Check
```
GET /health

Response: { "status": "ok" }
```

---

## Job Lifecycle

```
PENDING → STARTED → SUCCESS
                  ↘ FAILURE (retries exhausted)
                  ↘ TIMEOUT (exceeded timeout, signalled to stop)
         RETRYING ↗ (re-queued with exponential backoff)
REVOKED            (cancelled via API, skipped by worker)
```

---

## Benchmark Results

All results on x64-Release, 4 worker threads. Write benchmark: `semaphore=50`. Read benchmark: `semaphore=100`, 20k random reads from a 50k job dataset.

### Final LSM-tree Results

| Operation | Jobs | Throughput | P50 | P99 |
|---|---|---|---|---|
| Write | 50,000 | ~180 jobs/sec | 4.99ms | 10.94ms |
| Read  | 20,000 | ~8,200 reads/sec | 9.46ms | 15.89ms |

### SQLite vs LSM-tree (apples-to-apples, semaphore=50)

| Backend | Jobs | Throughput | P50 Latency | P99 Latency |
|---|---|---|---|---|
| SQLite + WAL + connection pool | 1,000 | 121.97 jobs/sec | 6.82ms | 32.66ms |
| SQLite + WAL + connection pool | 10,000 | 124.59 jobs/sec | 7.11ms | 13.84ms |
| **LSM-tree + batch WAL** | **1,000** | **174.26 jobs/sec** | **4.77ms** | **27.14ms** |
| **LSM-tree + batch WAL** | **10,000** | **194.75 jobs/sec** | **4.81ms** | **9.02ms** |

**Result: 1.56x throughput improvement, 35% lower P99 latency at 10k jobs.**

### Optimization Journey (SQLite baseline)

| Configuration | Jobs | Throughput | P50 Latency | P99 Latency |
|---|---|---|---|---|
| Baseline (new conn/req, no WAL) | 1,000 | 0.42 jobs/sec | 2427ms | 4676ms |
| + WAL mode | 1,000 | 1.54 jobs/sec | 652ms | 1197ms |
| + TCP connection pool | 1,000 | 5.79 jobs/sec | 175ms | 248ms |
| + Prepared statements (4 threads) | 1,000 | 22.05 jobs/sec | 46ms | 55ms |
| + Semaphore(50) concurrency control | 1,000 | 121.97 jobs/sec | 6.82ms | 32.66ms |
| + Semaphore(50) concurrency control | 10,000 | 124.59 jobs/sec | 7.11ms | 13.84ms |

### Key Findings

**Bottleneck 1 — SQLite fsync per write**
SQLite calls `fsync` on every write by default. Enabling WAL mode and `synchronous=NORMAL` reduced P50 from 2427ms to 652ms — a **3.7x improvement**.

**Bottleneck 2 — TCP connection overhead**
Opening a new TCP connection per HTTP request added ~100ms overhead per job. A persistent connection pool on the TypeScript side reduced P50 to 175ms — a further **3.7x improvement**.

**Bottleneck 3 — Unbounded client concurrency**
Firing 10k requests simultaneously caused all of them to compete for 10 TCP connections. Context-switch overhead dominated and throughput collapsed. Limiting concurrency to semaphore(50) — roughly 5x the connection pool size — keeps all connections busy without overwhelming the queue, producing a **146x improvement** from the unbounded baseline. But **146x improvement** is mostly a simple mistake fixed more than a improvement.

**Bottleneck 4 — WAL fsync per write (LSM)**
The initial LSM implementation called `file_.flush()` after every WAL append — one fsync per job. Switching to batched flushing every N writes (configurable `walBatchSize`, default 32) brought LSM throughput above SQLite. At most `walBatchSize` writes can be lost on a crash — the same durability tradeoff SQLite makes with `synchronous=NORMAL`.

**Bottleneck 5 — SSTableReader construction on every read**
Initially, every `get_job` call opened the SSTable file, loaded the index and Bloom filter from disk, performed the lookup, then discarded the reader. Under read load this was the dominant cost. Caching `shared_ptr<SSTableReader>` instances in `LSMStore` — with O(1) push on flush rather than full rebuild — eliminated repeated index loads and brought read throughput to ~8,200 reads/sec at P50 under 10ms.

---

## Design Decisions

**Why a custom `IJobStorage` abstraction?**
The task queue never talks to the storage backend directly — it talks to `IJobStorage`. Swapping SQLite for the LSM engine required changing one line in `main.cpp`. The interface made LsmStorage a drop-in replacement with zero changes to queue logic.

**Why an LSM-tree over SQLite?**
SQLite is a single-writer database — all worker threads serialise through one mutex. An LSM-tree's MemTable absorbs concurrent writes in memory and flushes to immutable files, avoiding the single-writer bottleneck. The `IJobStorage` abstraction made this a measurable, controlled experiment.

**Why a skip list for the MemTable?**
`std::map` is a red-black tree requiring a global mutex for thread safety. A skip list's pointer structure supports finer-grained locking at the node level. We use a coarse mutex for simplicity — the natural next step is a lock-free implementation using `std::atomic<Node*>` with acquire/release memory ordering, which is how LevelDB's MemTable works.

**Why a fixed-size SSTable footer?**
The SSTable is written sequentially — index and Bloom filter offsets aren't known until all entries are written. A fixed 512-byte footer at the end of the file lets any reader find it with a single `seekg(-512, ios::end)` without scanning. `static_assert(sizeof(Footer) == 512)` enforces this at compile time.

**Why tombstones instead of in-place deletion?**
SSTables are immutable — a key written to an older file can't be modified. A tombstone in a newer SSTable shadows all older versions of a key. Compaction drops both the tombstone and the old value once merged. Crucially, `remove()` on a key that only exists in an SSTable must still insert a tombstone into the MemTable — a delete is just a write with a special marker.

**Why TCP over HTTP for the internal daemon protocol?**
Lower overhead than HTTP for high-frequency daemon communication. The simple JSON envelope protocol is easy to implement on both sides and debuggable with `netcat`.

**Why cooperative cancellation over forced thread termination?**
C++ has no safe way to forcibly kill a running thread. Handlers receive a `CancelToken` (`std::shared_ptr<std::atomic<bool>>`) and check it periodically, ensuring clean resource cleanup on timeout or revoke.

**Why exponential backoff over fixed retry delay?**
Fixed delays cause retry storms — all failed jobs retry simultaneously. Exponential backoff spreads retries over time, reducing load on whatever resource caused the failure.

---

## Future Work

- **Lock-free MemTable** — replace the coarse mutex with `std::atomic<Node*>` forward pointers and acquire/release memory ordering, matching LevelDB's approach for higher concurrent write throughput
- **Background compaction** — trigger compaction on a background thread when SSTable count exceeds a threshold, bounding read amplification over time
- **Per-SSTable iterators in Compactor** — current compaction loads all entries into memory; a proper iterator-based k-way merge would keep only K entries in the heap at once
- **Async WAL writes** — flush WAL on a dedicated background thread to eliminate all I/O from the write hot path entirely
- **Secondary status index** — `load_pending_jobs` and `get_metrics` currently do a full scan; a separate index keyed by status would make these O(1)
- **gRPC transport** — replace the custom TCP protocol with gRPC for better tooling and type safety
- **Linux support** — replace Winsock2 with POSIX sockets; lsm-store itself is already cross-platform
- **Dead letter queue UI** — queryable endpoint for jobs that exhausted all retries