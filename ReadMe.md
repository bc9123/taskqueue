# TaskQueue

A distributed task queue system built from scratch in C++ and TypeScript. Jobs are submitted via a REST API, persisted to SQLite, and processed by a multi-threaded C++ worker daemon — with cooperative cancellation, exponential backoff retries, job timeouts, structured logging, and a full test suite.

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
                                          │  │   IStorage  │ │
                                          │  │  (SQLite)   │ │
                                          │  └─────────────┘ │
                                          └──────────────────┘
```

The TypeScript API is a thin gateway — it accepts HTTP requests and forwards them to the C++ daemon over a persistent TCP connection pool. All business logic, job scheduling, and persistence live in the C++ daemon.

---

## Features

- **Multi-threaded worker pool** — configurable number of worker threads processing jobs concurrently
- **Priority queue** — higher priority jobs processed first using a thread-safe `std::priority_queue`
- **SQLite persistence** — jobs survive daemon restarts; pending jobs reload on startup
- **Exponential backoff retries** — failed jobs retry with `2^n` second delays up to `max_retries`
- **Cooperative job cancellation** — handlers receive a cancel token and exit cleanly on timeout or revoke
- **Job timeouts** — jobs exceeding the configured timeout are signalled to stop and marked `TIMEOUT`
- **WAL mode SQLite** — Write-Ahead Log mode enabled for improved write throughput
- **Prepared statement caching** — all SQLite statements prepared once at startup and reused
- **Mutex-guarded storage** — thread-safe SQLite access across all worker threads
- **TCP connection pool** — TypeScript API maintains a pool of persistent connections to the C++ daemon with acquire timeout
- **Structured logging** — custom thread-safe logger with levels (DEBUG/INFO/WARN/ERROR/CRITICAL) and file output
- **JSON config file** — all runtime parameters configurable without recompiling
- **REST API** — submit, query, list, and cancel jobs over HTTP
- **Metrics endpoint** — real-time job counts by status
- **Test suite** — 18 unit and integration tests via Google Test
- **Benchmark suite** — async Python benchmark measuring throughput and latency percentiles

---

## Tech Stack

| Component | Technology |
|---|---|
| Worker daemon | C++20 |
| Persistence | SQLite3 (amalgamation) |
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
│       │   ├── Job.h                 # Job struct and JobStatus enum
│       │   ├── Queue.h/.cpp          # Thread-safe priority queue
│       │   ├── Dispatcher.h/.cpp     # Maps job types to handler functions
│       │   ├── ThreadPool.h/.cpp     # Worker thread management
│       │   ├── TcpServer.h/.cpp      # Winsock TCP server
│       │   ├── IJobStorage.h         # Abstract storage interface
│       │   └── SqliteStorage.h/.cpp  # SQLite implementation
│       ├── handlers/
│       │   └── DummyHandler.h/.cpp   # Example job handler
│       └── utils/
│           ├── Utils.h/.cpp          # ID generation, timestamps
│           ├── Logger.h/.cpp         # Thread-safe structured logger
│           └── Config.h/.cpp         # JSON config file reader
│   └── tests/
│       ├── TestQueue.cpp             # Queue unit tests
│       ├── TestDispatcher.cpp        # Dispatcher unit tests
│       ├── TestSqliteStorage.cpp     # SqliteStorage unit tests
│       └── TestIntegration.cpp       # End-to-end integration tests
├── taskqueue-api/
│   └── src/
│       ├── index.ts                   # Express app entry point
│       ├── routes/jobs.ts             # REST endpoints
│       └── protocol/client.ts         # TCP connection pool + protocol
├── benchmark.py                       # Async benchmark script
├── config.json                        # Runtime configuration
└── taskqueue.cpp                      # Main entry point
```

---

## Getting Started

### Prerequisites

- Visual Studio 2022 with C++20 support
- CMake 3.14+
- Node.js 18+
- Python 3.8+ with `aiohttp` (`pip install aiohttp`)

### Build & Run

**1. Build the C++ daemon**

Open the repository in Visual Studio, select `x64-Release`, and build (`Ctrl+Shift+B`).

**2. Create a config file**

Create `config.json` next to the executable:

```json
{
    "port": 9000,
    "threadCount": 8,
    "jobTimeoutSeconds": 30,
    "dbPath": "jobs.db",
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

Tests are built automatically alongside the main executable. From the build output directory:

```bash
taskqueue-tests.exe
```

Or via CTest:

```bash
ctest --output-on-failure
```

### Test Coverage

| Suite | Tests | What it covers |
|---|---|---|
| QueueTest | 4 | Push/pop, priority ordering, shutdown unblocking, is_empty |
| DispatcherTest | 3 | Known handler dispatch, unknown handler throws, re-registration |
| SqliteStorageTest | 6 | Add, get, update, delete, load pending, metrics |
| IntegrationTest | 5 | Success path, unknown type failure, cancel/revoke, retry exhaustion, timeout |

---

## API Reference

### Submit a Job
```
POST /jobs
Content-Type: application/json

{
  "type": "dummy",
  "payload": "{}",
  "priority": 1
}

Response: { "id": "1778945954642-8074" }
```

### Get Job Status
```
GET /jobs/:id

Response: {
  "id": "...",
  "type": "dummy",
  "status": "SUCCESS",
  "created_at": 1778945954642,
  "updated_at": 1778945954891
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

Response: {
  "SUCCESS": 1000,
  "PENDING": 12,
  "FAILURE": 3
}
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

Run with `python benchmark.py` while the daemon and API are running.

### Optimization Journey

| Configuration | Jobs | Throughput | P50 Latency | P99 Latency |
|---|---|---|---|---|
| Baseline (new conn/req, no WAL) | 1000 | 0.42 jobs/sec | 2427ms | 4676ms |
| + WAL mode | 1000 | 1.54 jobs/sec | 652ms | 1197ms |
| + TCP connection pool | 100 | 8.22 jobs/sec | 120ms | 133ms |
| + TCP connection pool | 1000 | 5.79 jobs/sec | 175ms | 248ms |
| + Bug fixes + prepared statements (4 threads) | 100 | 22.05 jobs/sec | 46ms | 55ms |
| + Bug fixes + prepared statements (4 threads) | 1000 | 6.33 jobs/sec | 163ms | 228ms |
| + Bug fixes + prepared statements (4 threads) | 10000 | 0.85 jobs/sec | 1183ms | 1588ms |

### Key Findings

**Bottleneck 1 — SQLite fsync per write**
By default SQLite calls `fsync` on every write. Enabling WAL mode (`PRAGMA journal_mode=WAL`) and setting `PRAGMA synchronous=NORMAL` reduced P50 latency from 2427ms to 652ms — a **3.7x improvement**.

**Bottleneck 2 — TCP connection overhead**
Opening a new TCP connection per HTTP request added ~100ms overhead per job. Implementing a persistent connection pool on the TypeScript side reduced P50 to 120ms at 100 jobs — a further **5.4x improvement**.

**Bottleneck 3 — SQLite mutex contention at scale**
After adding thread-safe storage and prepared statement caching, the remaining bottleneck at 10k jobs is the single writer mutex serialising all worker threads. SQLite is a single-writer database by design — truly parallel writes require either write batching (accumulate updates in memory, flush in a single transaction) or replacing the storage backend entirely. This is the planned Phase 2.

---

## Registering Custom Job Handlers

Implement a handler function matching the signature:

```cpp
void my_handler(const Job& job, Dispatcher::CancelToken cancel) {
    // parse job.payload (JSON string)
    // check cancel->load() periodically and return early if true
    // throw std::exception on failure (triggers retry)
}
```

Register it in `main.cpp`:

```cpp
dispatcher.register_handler("my_job_type", my_handler);
```

Submit jobs of that type via the API:

```json
{ "type": "my_job_type", "payload": "{\"key\": \"value\"}" }
```

---

## Design Decisions

**Why a custom `IStorage` abstraction?**
The task queue never talks to SQLite directly — it talks to `IJobStorage`. This means the storage backend is swappable without touching queue logic. See Future Work.

**Why TCP over HTTP for the internal protocol?**
Lower overhead than HTTP for the high-frequency daemon communication. The simple JSON envelope protocol is easy to implement on both sides and easy to debug with `netcat`.

**Why cooperative cancellation instead of forced thread termination?**
C++ has no safe way to forcibly kill a running thread. Instead, handlers receive a `CancelToken` (`std::shared_ptr<std::atomic<bool>>`) and check it periodically. This ensures clean resource cleanup and predictable behaviour on timeout or revoke.

**Why exponential backoff and not fixed retry delay?**
Fixed delays cause retry storms — all failed jobs retry simultaneously. Exponential backoff spreads retries out over time, reducing load on whatever resource caused the failure.

---

## Future Work

- **Custom storage engine** — replace SQLite with a purpose-built LSM-tree key-value store in C++. The `IJobStorage` interface makes this a drop-in swap. This is the planned Phase 2 and the primary path to solving the 10k throughput ceiling.
- **Write batching** — accumulate status updates in memory and flush to SQLite in a single transaction to reduce mutex contention without replacing the storage layer.
- **Async logging** — write logs on a dedicated background thread to eliminate logging from the hot path.
- **Non-blocking retry backoff** — re-queue jobs with a `next_run_at` timestamp instead of sleeping the worker thread during backoff.
- **gRPC transport** — replace the custom TCP protocol with gRPC for better tooling and type safety.
- **Dead letter queue UI** — queryable endpoint for jobs that exhausted all retries.
- **Linux support** — replace Winsock2 with POSIX sockets for cross-platform support.
- **Request batching** — batch multiple job submissions into a single TCP write to improve throughput at scale.