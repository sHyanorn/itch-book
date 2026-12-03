# Protocol

Version 1, 2026-12-03. This document fixes what the results on the final file are judged by: the completeness checks, the two correctness checks R-a and R-b with what counts as agreement and which exceptions are allowed, and how the benchmarks run. Section 1 says when it is frozen and what may change afterwards.

Terms used throughout:

- **This book**: the book that `itchbook` builds.
- **Frame**: one record of the file: a two-byte big-endian length, then that many bytes, the **payload** (BinaryFILE 1.00). A **message** is the payload of a frame whose length is not zero. A frame of length zero is the end frame.
- **Slot**: a measurement period in which nothing runs on the laptop except the measurement and its checks (section 6).
- **Development file**: `20191230.BX_ITCH_50.gz` (Nasdaq BX, 2019-12-30). **Final file**: `12302019.NASDAQ_ITCH50.gz` (The Nasdaq Stock Market, 2019-12-30).

## 1. Freeze, runs and changes

### 1.1 The development file

Code, checks, exception classes, R2 mechanisms (section 5.6) and this document may change while the development file's results are looked at. Its results are published as development results and are not judged against the criteria. R-a's premise (section 4) is a description of Nasdaq's rule; on the BX file the same checks run as a development test of the code.

### 1.2 What the freeze fixes

The frozen set is:

- this document, all sections;
- SPEC.md section 4 (message types and lengths, used by C1) and section 7 (book rules, which define a live order);
- the code that produces the checks: the tagged tree's `src/`, `include/`, `tools/`, `scripts/` and CMake files, including `itchbook check`, `itchbook dump`, `tools/meatpy_dump.py`, `tools/compare.py` and the pinned versions of the reference implementations;
- the choices made on the development file, written into section 6.8.

### 1.3 How it is frozen

- An annotated tag `protocol-freeze` is made on a commit of `main` that contains the whole frozen set, and is pushed to the public repository before the final file is decompressed or decoded. The tag is then public before any result on the final file exists, and every commit of the run log (section 1.5) descends from it.
- Until then the final file may be downloaded and its MD5, its SHA-256 and the SHA-256 of its first MiB computed, which reads only its compressed bytes. It is kept in its own directory, named by `ITCH_FINAL`, apart from the development file.
- Published results of other projects on the final file are not read before the freeze; any that is read is listed in BENCHMARKS.md with the date.

### 1.4 The guard

`itchbook` refuses to decompress or decode the final file unless the build it runs from contains the tag. At every build, a CMake script records whether `git merge-base --is-ancestor protocol-freeze HEAD` succeeds and whether the working tree is clean, and builds the answer into the binary with the commit hash; a tree without git metadata is recorded as lacking the tag. At run time `itchbook` recognises the final file by its size, 3,524,013,057 bytes, or by the SHA-256 of its first MiB, which is committed before the freeze; if either matches and the build lacks the tag or came from a dirty tree, it stops before decompressing or decoding the file. `tools/meatpy_dump.py` makes the same check with `git` at run time. The decompressed copy that martinobdl/ITCH reads is written only by `itchbook inflate`, so it passes the same guard.

### 1.5 The run log

Every run of `itchbook`, `tools/meatpy_dump.py` or martinobdl/ITCH on the final file, or on its decompressed copy, after the freeze appends to `bench-results/final/runs.jsonl`: the commit, the UTC start time, the command line, and at the end the UTC end time, the SHA-256 of every output file and the exit status. `itchbook` and `tools/meatpy_dump.py` write the start line before they decompress or decode the input, so a run that never ends leaves a start line without an end. A script wraps each martinobdl/ITCH run the same way. The log is committed after each run, and every run in it is published (section 7).

### 1.6 Which run counts

- Completeness, R-a and R-b: the first complete run after the freeze. A run is complete when it read the whole file and wrote every output it is defined to write.
- Benchmarks: the first slot whose preconditions pass (section 6.6). A second slot runs only for a configuration that got no figures in the first; every slot is published.
- A later run never replaces the one that counts; it is reported beside it, with its own statuses.

### 1.7 Changes after the freeze

- The frozen set changes only to fix a defect: code that does not do what the frozen text states. Each fix is a dated entry in section 8 that names the defect, the frozen text the code broke, and a test on synthetic messages or the development file that shows it. A rerun after the fix is reported beside the run that counts, never in its place.
- No exception class, R2 mechanism, criterion or threshold is added or changed after the freeze. An observation the frozen text did not foresee is reported under the limits of BENCHMARKS.md.
- If the final file was decompressed or decoded before the tag was pushed, or the frozen set changed in any other way, every result on the final file is published marked "freeze broken" and no criterion is called met.

## 2. Statuses

Every check, and every criterion built from checks, is reported with exactly one status:

| Status | When | Consequence |
|---|---|---|
| **met** | The check ran to its end and its criterion holds | Stated as met |
| **not met** | The check ran to its end and its criterion fails | Stated as not met, with the counts that fail it |
| **not run** | The check could not run to its end: a build failure, a tool failure (an installation failure, a crash, an input refused, no output written), or a run that never completed | Stated as not run, with the reason; never counted as met |

How statuses combine:

- **Completeness** is met if C1, C2, C3 and C5 are met. If it is not met or not run, R-a and R-b on that file are not run, with completeness as the reason, and its benchmark figures are published marked as from a file that failed completeness.
- **R-a** is not run if completeness is not met or not run, or if `itchbook check` did not complete.
- **R-b** has a status per symbol (section 5.7). Over all symbols: not met if any symbol is not met; otherwise not run if any symbol is not run; met only if every symbol is met.
- **A benchmark configuration** is not run if it has no figures (section 6.5).

## 3. Completeness

On each file, by `itchbook check`. The specification states that `O` is the first message of a day and `C` always the last (TotalView-ITCH 5.0, section 4.1), and that stock locate codes are communicated through Stock Directory messages (section 2). The rest of C3 and C5 is this project's expectation of a whole day, which the development file tests first.

| ID | Check | Criterion |
|---|---|---|
| C1 | Every payload's length equals the length of its type in SPEC.md section 4, and every type is in that table | Must hold. At the first violation the whole `check` run stops; C2 to C6 are then not run |
| C2 | The decompression library chosen in section 6.8 reports the CRC-32 and the length field (the uncompressed size modulo 2^32, RFC 1952) of every gzip member as correct, and the decompressed stream ends exactly at the end of a frame, the end frame of C4 included | Must hold |
| C3 | The first message is System Event `O` and the last message is System Event `C`; each of the events `O`, `S`, `Q`, `M`, `E`, `C` occurs exactly once, in that order. Other System Event codes are counted and reported and do not fail C3 | Must hold |
| C4 | An end frame follows the last message | Reported, not a criterion. BinaryFILE defines it; whether these sample files carry it is not documented |
| C5 | Every message with a nonzero stock locate code carries a code announced by an earlier Stock Directory message | Must hold |
| C6 | Timestamps never decrease from one message to the next | Reported as a count of decreases, not a criterion |

## 4. R-a: the exchange's own executions

The exchange reports each execution of a displayed order as an Order Executed (`E`) or Order Executed With Price (`C`) message naming the order. If this book is right, that order is live and has the shares, and, for an `E` message, sits at the best price of its side. In a 2015 rule filing Nasdaq describes its Rule 4757 as ranking orders for execution "first by price", then displayed before non-displayed, then by time (SEC Release No. 34-74558, note 11). The text of the rule in force on 2019-12-30 was not read; R-a tests this premise on the file instead of assuming it.

### 4.1 Definitions

- **Live order**: added by `A`, `F` or as the new reference of `U`, and not yet removed (SPEC.md section 7). Its **shares** are its remaining displayed shares.
- **Best price of a side**: the highest price among the symbol's live buy orders, or the lowest among its live sell orders, before the message is applied.
- **Market Hours**: from System Event `Q` to System Event `M`, in file order. The specification says that `Q` marks the time when Market Hours orders become available for execution and `M` the time when they no longer are (section 4.1).
- **Trading**: the symbol's last Stock Trading Action (`H`) has state `T`, and its last Operational Halt (`h`) with the file's own market code (`Q` for Nasdaq, `B` for BX), if there is one, has action `T`. Before its first `H` message a symbol is not trading: the specification tells firms to treat a symbol missing from the pre-opening spin as halted (section 4.2.2).
- **Crossed or locked**, for a book at a moment: both sides have live orders, and the best bid is at or above the best ask.

### 4.2 A1: references and sizes

For each `E`, `C`, `X`, `D` and `U` message, in this order, the first check that fails gives the kind:

1. unknown reference: the order reference names no live order;
2. other locate: the order's stock locate code differs from the message's;
3. too many shares (`E`, `C`, `X` only): the message's shares exceed the order's shares;
4. reference already live (`U` only): the new reference names a live order.

For each `A` and `F` message: reference already live, if its reference names a live order.

- **Criterion**: 0 failures. No exception class.
- A message that fails leaves this book unchanged; for a `U`, the original order stays and the new one is not added. R-b still writes a row for it (section 5.4).

### 4.3 A2: the best price

For each `E` message that passes A1: the order's price equals the best price of its side.

A failure is put in the first class it matches:

| Class | Condition before the message is applied | Allowed |
|---|---|---|
| K1 | Outside Market Hours | Any number, reported by symbol |
| K2 | The symbol is not trading | Any number, reported by symbol |
| K3 | This book is crossed or locked for the symbol, and so is each reference implementation's book in R-b: in each reference's row for the symbol's previous book message, the best bid is at or above the best ask | Any number, reported by symbol |
| K4 | None of the above, including every failure on a crossed or locked book of a symbol outside R-b or not confirmed by both references | 0 |

K1 rests on the specification's own description of `Q` and `M` (section 4.1 above): outside Market Hours the displayed book can hold orders that are not available for execution. K3 counts only when both references show the same crossed or locked book, so an error of this book that crosses it cannot excuse itself. R-a is therefore classified after R-b has run.

`C` messages that pass A1 are not held to A2. The specification sends them when an order executes at a price different from its display price, and says such executions may be marked non-printable when a later bulk print will report them, for example in a cross. They are counted by their Printable flag and by whether the order was at the best price of its side.

### 4.4 A3: time priority (information, no criterion)

The fraction of `E` messages passing A2 whose order was at the head of the queue of its price level. An order joins the tail of its queue when added by `A`, `F` or `U`; `X` and partial executions keep its place (SPEC.md section 7).

### 4.5 Result

R-a is **met** if A1 has 0 failures and K4 has 0 messages, and not met otherwise; not run as section 2 says. Reported in any case: messages by type; A1 failures by kind; `E` messages, passes of A2, and K1 to K4 by symbol; `C` messages that pass A1, by Printable flag and by best price or not; the A3 fraction; the numbers of Trade (`P`), Cross Trade (`Q`) and Broken Trade (`B`) messages; the peak number of live orders over the file, all symbols together; live orders after the last message.

## 5. R-b: two independent implementations

### 5.1 The implementations

| | martinobdl/ITCH | MeatPy |
|---|---|---|
| Version | commit `2c3ab0305ab51788ce3283d176e13d6b2910e62b` | 0.5.0 from PyPI, installed with hashes |
| Language, licence | C++11, Apache-2.0 | Python, BSD-3-Clause |
| Build or install | its Makefile with GCC 13.3.0, with the Makefile's own `CXXFLAGS` given on the `make` command line plus `-include cstdint`: its `include/utility.hpp` uses `uint64_t` and the other fixed-width integer types without including `<cstdint>`, which GCC 13's standard headers no longer include. If its `-Werror` stops the build, the same flags without `-Werror`. The command is recorded. Its source is not changed | a virtual environment with `meatpy==0.5.0` and its dependency `pyarrow` |
| Run | `scripts/martinobdl.sh` runs `bin/BookConstructor RAW DIR/ DIR/ 5 SYMBOL` on the copy written by `itchbook inflate`, once per symbol. Its wrapper script is not used (DATA.md) | `tools/meatpy_dump.py`: `ITCH50MessageReader` reads the `.gz`; `ITCH50Writer` keeps the messages of the compared symbols in an intermediate file; one `ITCH50MarketProcessor` per symbol runs over it |
| Output | a message CSV and a book CSV with one row each per message it accepts, joined row by row | one CSV per symbol |

The decompressed copy and the intermediate file of `ITCH50Writer` are derived data: they stay on the laptop and are deleted with the rows after the comparison.

### 5.2 MeatPy's exceptions and the end frame

- `tools/meatpy_dump.py` writes a row for every book message of the symbol, also when MeatPy raised on it; the row is MeatPy's book as the exception left it.
- Every exception is recorded with the position of the message being processed. MeatPy raises its priority errors as an `ExecutionPriorityExceptionList` during a later execution or at the end of the day, after applying each execution (`src/meatpy/lob.py` and `src/meatpy/level.py` at v0.5.0), so the script also records the timestamps and order references held in the exception's arguments.
- MeatPy's reader raises `ValueError` on a payload of length zero. The script treats that at the end of the input as the end frame of C4, not as a message exception.

### 5.3 The symbols

The symbols considered are those with at least one book message (`A`, `F`, `E`, `C`, `X`, `D`, `U`); there are N of them. They are ranked by their number of book messages, ties broken by the lower stock locate code. The ranks compared are those of 1, 2, 3, 5, 10, 30, 100, 300, 1000 and 3000 that are at most N, and also rank N if N is below 3000 and not already in that list. With N of 2,500 the ranks are 1, 2, 3, 5, 10, 30, 100, 300, 1000 and 2500; with N of 500 they are 1, 2, 3, 5, 10, 30, 100, 300 and 500. `itchbook check` computes the ranking. The same rule applies to both files.

### 5.4 Rows

- One row per book message of the symbol, in file order, written after the message is applied. A message belongs to the symbol whose stock locate code it carries.
- Key: the timestamp in nanoseconds, the type, and the order reference (for `U`, the new reference). In its type column martinobdl writes `A` for `A` and `F`, `D` for `D` and `X`, `R` for `U`, and `E`, `C` and `P` unchanged; its types are compared after that mapping, and its `P` rows are dropped. MeatPy's processor turns timestamps into microseconds, so `tools/meatpy_dump.py` writes the message's own nanosecond timestamp.
- Values: price and total shares of levels 1 to 5 on both sides. A missing level is written as two empty fields by all three; that is the only form of a missing level.

### 5.5 Agreement

- This book is compared with each reference by that reference's own rule; a row agrees with a reference when every value is equal under its rule.
- With MeatPy, prices and shares are compared as integers.
- martinobdl stores a price as the `double` result of the integer divided by 10,000 and writes it through an output stream with the default precision of six significant digits, the `%g` format. `tools/compare.py` writes this book's price as `'%.6g' % (raw / 10000)` in Python, the same double division followed by a correctly rounded `%g` conversion, and compares the text; shares are compared as integers. Before the freeze this is checked by running martinobdl/ITCH on a synthetic file whose prices cover every digit position up to 200,000.0000, and every printed price must equal the script's text. This is the only floating point in the repository: the book, the checks and every output of `itchbook` stay in integers.
- Six significant digits cannot show the cents of prices at or above 10,000.00. A row is **high-priced** if any price in this book's levels 1 to 5, on either side, is at or above 10,000.0000. High-priced rows are classified like every other row and are also counted separately; for them the comparison with martinobdl covers six significant digits only, which is stated with the results.
- **Alignment**: for each reference, the rows of a symbol must equal this book's rows in number, and their keys must be equal row by row. At the first mismatch the symbol's comparison stops and is reported with the rows compared so far.

### 5.6 Classes and mechanisms

| Class | Row | Allowed |
|---|---|---|
| Agree | This book agrees with both references | |
| R2 | This book agrees with exactly one reference | Any number, if each R2 row matches a mechanism in the frozen list below; such rows are explained |
| R1 | This book agrees with neither reference | 0 |

The list of mechanisms is written from the development file and frozen with this document. Each entry gives an identifier, the reference it concerns, the reference's code line, the specification's text that this book follows and the reference departs from, and a rule over the row and its message that `tools/compare.py` applies to assign rows to it without judgement. An R2 row on the final file that matches no frozen mechanism is unexplained. Any explanation written for it afterwards is published marked post hoc and does not make it explained. If this book and a reference share an error, their rows agree and R-b cannot see it; this is stated as a limit.

| ID | Reference | Code line | Specification | Rule |
|---|---|---|---|---|
| | | | | |

### 5.7 Status per symbol

- **Met**: both references ran to the end, no alignment mismatch, R1 has 0 rows, and every R2 row is explained.
- **Not met**: an alignment mismatch, an R1 row, or an unexplained R2 row.
- **Not run**: a reference failed to build, install or run, crashed, or wrote no rows for the symbol.

Reported per symbol: rows, agreeing rows, R2 rows by mechanism and reference, unexplained R2 rows, R1 rows, high-priced rows by class, MeatPy exceptions by class, and each tool's wall time.

## 6. Benchmarks

### 6.1 Machine

One laptop: Intel Core Ultra 7 256V, 4 performance cores and 4 low-power efficient cores, 8 threads, AVX2 without AVX-512, 12 MB cache, 16 GB LPDDR5X at 8533 MT/s; Windows 11; WSL2 with Ubuntu 24.04, 8 vCPUs and about 11 GiB of memory; GCC 13.3.0. Each result file records the kernel, the compiler, the flags, the commit, the SHA-256 of the input and `lscpu`.

### 6.2 Builds

Both from the same commit, `-std=c++20`, no LTO, no profile-guided optimisation, the decompression library of section 6.8 linked statically:

| Build | Flags |
|---|---|
| `portable` | `-O2 -DNDEBUG` |
| `native` | `-O3 -march=native -DNDEBUG` |

### 6.3 Modes

Every mode reports messages per second: the number of messages in the file divided by the time of the timed part.

| Mode | Timed part |
|---|---|
| `inflate` | Decompression only; the output is discarded |
| `decode` | Decompression, framing and decoding, one 1 MiB block after the other; the decoder's time is summed over blocks; no book |
| `handler` | Decompression, decoding and the book, one block after the other; the time of decoding and the book is summed over blocks. Also reported: wall time end to end |
| `latency` | As `handler`, with each message timed; reported as percentiles of the time per message, by type and over all messages |
| `handler-memory` | Development file only: the file is decompressed into memory before timing; then as `handler` |

### 6.4 Timer

- The time stamp counter, read with `lfence` before and after the timed region. Its rate is calibrated against `clock_gettime(CLOCK_MONOTONIC)` over 1 s before and after each run.
- Required: `constant_tsc` and `nonstop_tsc` among the flags in `/proc/cpuinfo`. If they are missing, `clock_gettime(CLOCK_MONOTONIC)` is the timer instead, by an amendment made before the freeze.
- Per-message times go into a histogram with 128 buckets per power of two of cycles, so each bucket is less than 0.8% wide relative to its value.
- The cost of an empty timed region is measured 10 million times in every run; its p50 and p99 are reported beside the results and not subtracted.

### 6.5 Rounds and figures

- The process is pinned to one vCPU with `taskset -c 2`. Which physical core, performance or low-power, runs that vCPU is up to Windows and is not controlled.
- Each slot starts with one warm-up run of every configuration, not counted.
- Then 10 rounds (5 for `latency`). Each round runs every configuration once, in an order that rotates by one position each round.
- Figures per configuration: the median over valid rounds, with the minimum and maximum. Percentiles come from each run's histogram and are reported the same way. Every round is kept in `bench-results/`.
- A configuration gets figures only with at least 8 valid rounds of 10, or 4 of 5; otherwise it has no figures and is reported as not run.
- Two configurations are called different only if their ranges over rounds do not overlap; otherwise "no difference shown".

### 6.6 Preconditions

Before each slot, `scripts/precheck.sh` (in WSL) and `scripts/precheck.ps1` (on Windows) check, and write to `bench-results/<slot>/precheck.txt`: that no other job runs on the machine; that the 1-minute load average in WSL is below 0.5; that Windows' total CPU use, sampled by `typeperf "\Processor(_Total)\% Processor Time" -si 1 -sc 60`, averages below 10%; and that the laptop is on mains power, which `Win32_Battery` reports as any `BatteryStatus` other than 1 (discharging). A failed check is repeated after 5 minutes; after three failures the slot runs nothing and is listed, and the measurement moves to a later slot.

### 6.7 An invalid run

- A precondition was not met, or another job ran during the slot.
- Its message count or any of its digests differs from the correctness run on the same file.
- The two TSC calibrations of the run differ by more than 0.1%.
- It crashed or was stopped.

Invalid runs stay in `bench-results/`, listed with the reason, and are not used for figures. A configuration may be rerun at most twice in a slot; every attempt is listed.

### 6.8 Choices made on the development file

Before the freeze, three choices are measured on the development file, `native` build, in one slot: the decoding variants of DECISIONS.md D005 in `decode` mode; zlib-ng against zlib (D006) in `inflate` mode; the three level structures of D009 in `handler` mode (10 rounds) and `latency` mode (5 rounds). Google Benchmark v1.10.0 microbenchmarks on synthetic messages (`--benchmark_repetitions=10 --benchmark_enable_random_interleaving=true`) are reported beside them. An alternative replaces a default only if it is faster and the ranges do not overlap (section 6.5); the defaults are `memcpy` decoding, zlib-ng and, among the level structures, the one with the highest median throughput, or, if its range overlaps another's, the one of those two with the lower median p99. The choices are written into this table at the freeze, and the final file runs them in both builds.

| Choice | Result on the development file | Chosen |
|---|---|---|
| Decoding (D005) | | |
| Decompression library (D006) | | |
| Level structure (D009) | | |

### 6.9 No performance threshold

The benchmarks set no threshold. Every figure is a result on this laptop, as section 6.1 describes it, and is not judged as met or not met; met and not met apply to completeness, R-a and R-b only.

## 7. What is published

- Every run in the run log of section 1.5, each with its statuses.
- The verdicts come from the runs that count (section 1.6); reruns are shown beside them, never in their place.
- Each criterion is stated as met, not met or not run (section 2). Development results are published as such (section 1.1).
- Published and withheld material is listed in DATA.md.

## 8. Amendments

- Before the freeze, any part of the frozen set may change. Each change to a criterion, a class, a mechanism or a threshold is entered here with its date and its evidence from the development file or from synthetic tests.
- After the freeze, entries are defect fixes only, as section 1.7 says; an entry cannot change a criterion, a class, a mechanism or a threshold, and this section's rules are themselves frozen.
- Entries are commits to this file on `main`.

| Date | Section | Change | Evidence |
|---|---|---|---|
| 2026-12-03 | 6.9; SPEC.md section 10 | The first version's two performance thresholds (handler throughput at least 10 million messages per second, median of the rounds; p99 time per message at most 1 µs) are removed; benchmark figures are reported without a threshold | Removed before any benchmark ran and before the development file was downloaded |
| 2026-12-03 | 5.1 | martinobdl/ITCH is built with `-include cstdint` added to its own flags on the `make` command line | At commit 2c3ab03, `make` with GCC 13.3.0 stops at include/utility.hpp:16 ('uint64_t' does not name a type); with the flag it builds under -Werror with no warning |
