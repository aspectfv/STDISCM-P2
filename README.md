# STDISCM P2 - LFG Dungeon Queue

Simulates the LFG (looking for group) dungeon queue of an MMORPG. Players in
queue (tanks, healers, dps) are formed into standard parties of 5 (1 tank,
1 healer, 3 dps). At most `n` dungeon instances can be active at once. Each
party clears its dungeon in a random time between `t1` and `t2` seconds.

One thread per complete party. Parties enter in strict FIFO order and no more
than `n` are ever active simultaneously.

## Input

Read from stdin, one value per prompt:

| value | meaning |
|---|---|
| `n`  | max concurrently active instances (> 0) |
| `t`  | tanks in queue (>= 0) |
| `h`  | healers in queue (>= 0) |
| `d`  | dps in queue (>= 0) |
| `t1` | fastest clear time in seconds (>= 0) |
| `t2` | slowest clear time in seconds (>= t1, expected <= 15) |

Complete parties formed: `min(t, h, d / 3)`.

## Output

Every time an instance changes (party enters or clears), the status of all
instances is printed:

```
Instance 1: active
Instance 2: empty
Instance 3: active
```

After all parties finish, a summary:

```
Instance 1 served 2 parties, total time served 7 seconds
Instance 2 served 1 parties, total time served 3 seconds
Total complete parties formed: 3
Leftover players: 0 tanks, 2 healers, 1 dps
```

## Build

```
make
```

or by hand:

```
g++ -std=c++17 -O2 -pthread main.cpp -o lfg_sim
```

Windows / MinGW: drop `-pthread`, add `.exe`.

## Run

```
./lfg_sim
```

## Synchronization mechanisms

Only C++ standard library primitives: `std::mutex`, `std::condition_variable`,
`std::unique_lock`, `std::thread`. No semaphores - the counting is done by an
`available_instances` counter (starts at `n`) and FIFO ordering by a
`currentTurn` ticket counter (starts at 0, each party's id is its ticket).

A party thread:

1. locks the mutex and waits on the condition variable until
   `partyId == currentTurn && available_instances > 0` (predicate form of
   `cv.wait`, so spurious wakeups just re-check)
2. takes the first empty instance, decrements `available_instances`,
   increments `currentTurn` immediately (so the next party can enter while
   this one is still running), prints status, unlocks, notifies all
3. sleeps for a random `t1..t2` seconds without holding the mutex
4. relocks, frees the instance, updates the instance counters, increments
   `available_instances`, prints status, unlocks, notifies all

### Max active instances

`available_instances` starts at `n`. Entering requires
`available_instances > 0` and decrements it; leaving increments it. So active
parties = `n - available_instances`, which can never exceed `n`.

### Deadlock prevention

- there is exactly one mutex, so no lock-ordering cycles are possible
- `cv.wait` releases the mutex while the thread is blocked, so a waiting
  party never holds anything another party needs
- the mutex is only held for short check/update sections, never during the
  dungeon-run sleep
- no thread waits while holding a resource another thread needs, so no
  circular wait can form

### Starvation prevention

- each party gets a FIFO ticket: its `partyId`
- a party can only enter when `partyId == currentTurn`, and `currentTurn`
  only advances by 1 each time a party enters
- so parties are admitted strictly in order; a later party can never
  permanently bypass an earlier one, and every party eventually gets a turn
  because every finished run frees an instance and wakes the waiters
