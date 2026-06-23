# 🚢 Ferry Simulation — Feribot Simülasyonu

> **Operating Systems Course Project**  
> Multithreaded ferry simulation using POSIX threads, semaphores, and mutexes in C.


## 📌 Project Overview

This project simulates a **ferry transporting vehicles between two riverbanks** (Left and Right). Each vehicle is represented as an independent **POSIX thread**, and their interactions are synchronized using **semaphores**, **mutexes**, and **condition variables** — key concepts from Operating Systems concurrency.

The simulation ends when **all 30 vehicles have crossed twice and returned to their original starting banks**.

---

## 🚗 Vehicle Types

| Type     | Count | Weight (units) |
|----------|-------|----------------|
| Car      | 12    | 1              |
| Minibus  | 10    | 2              |
| Truck    | 8     | 3              |
| **Total**| **30**| —              |

---

## ⚙️ How It Works

```
[Vehicle Arrives at Active Bank]
         ↓
[Passes Through Toll Booth]   ← Semaphore (1 vehicle per booth at a time)
         ↓
[Waits in Square]             ← Mutex + Condition Variable (waits for all vehicles)
         ↓
[Boards the Ferry]            ← Weight-based capacity check (max 20 units)
         ↓
[Ferry Departs → Arrives at Other Bank]
         ↓
[Vehicles Disembark & Process Repeats]
```

### Ferry Departure Conditions
The ferry departs when **one** of the following occurs:
1. Ferry reaches its **maximum weight capacity** (20 units).
2. The **next vehicle doesn't fit** — ferry departs with current load.
3. **All available vehicles** have attempted to board.

---

## 🔐 Synchronization Mechanisms

| Mechanism              | Role                                                        |
|------------------------|-------------------------------------------------------------|
| `sem_t` (Semaphore)    | Controls toll booth access — 1 vehicle per booth at a time  |
| `pthread_mutex_t`      | Protects shared ferry and square state                      |
| `pthread_cond_t`       | Signals when all vehicles have gathered in the square       |
| `pthread_t`            | Each vehicle runs as an independent thread                  |

### Toll Booths
- **4 toll booths** total (Toll-1, Toll-2, Toll-3, Toll-4)
- Left bank uses Toll-1 and Toll-2
- Right bank uses Toll-3 and Toll-4
- Each booth is protected by a **binary semaphore**

---

## 🏗️ Project Structure

```
.
├── osproject.c       # Full C source code
├── osproject         # Compiled binary (Linux)
├── README.md         # This file
└── *.pdf             # Project report
```

---

## 🚀 Compilation & Execution

### Requirements
- GCC compiler
- POSIX-compatible system (Linux / macOS / WSL on Windows)

### Compile

```bash
gcc osproject.c -o osproject -lpthread
```

### Run

```bash
./osproject
```

---

## 📋 Sample Output

```
=== Starting banks for all vehicles ===
[Car-1] Starting bank: Left
[Car-2] Starting bank: Right
...
=== Ferry will depart from Left bank first ===

=== Ferry is at Left Bank. Vehicles on Active Bank are Being Processed ===
[Car-1] Left bank - Passing through Toll-1
[Car-3] Left bank - Passing through Toll-2
[Car-1] Waiting in square...
...
[Car-1] Boarded ferry. Total weight: 1 units (1 vehicles)
...
--- Ferry capacity full, departure signal given! ---

=== Ferry departing from Left bank ===
=== Ferry arrived at Right bank ===
...
=== All vehicles returned to their original banks. Simulation ending ===
```

---

## 🏁 Termination Condition

The simulation terminates when **every vehicle** satisfies both:
- `crossed_count == 2` (has made exactly 2 crossings)
- `bank == starting_bank` (is back at its original bank)

---

## 📚 Key Concepts Demonstrated

- **Multithreading** with POSIX `pthreads`
- **Semaphores** for resource access control
- **Mutex locks** for critical section protection
- **Condition variables** for thread synchronization and signaling
- **Producer-Consumer** style boarding logic
- **Deadlock prevention** via structured lock ordering

---

## 🎓 Course Information

**Course:** Operating Systems  
**Semester:** 2024–2025
