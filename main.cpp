#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <random>
#include <algorithm>
#include <limits>

struct Instance {
    bool active = false;
    int partiesServed = 0;
    int totalTimeServed = 0;
};

// shared state, everything below guarded by mtx
std::vector<Instance> instances;
std::mutex mtx;
std::condition_variable cv;
int available_instances;
int currentTurn = 0; // fifo ticket - party i cant enter before party i-1 has entered

void printStatus() {
    // caller must hold mtx, otherwise lines from two parties interleave
    std::cout << "-----------------------------\n";
    for (size_t i = 0; i < instances.size(); i++) {
        std::cout << "Instance " << (i + 1) << ": "
                  << (instances[i].active ? "active" : "empty") << "\n";
    }
    std::cout << "-----------------------------\n";
}

void partyRun(int partyId, int t1, int t2) {
    std::unique_lock<std::mutex> lock(mtx);

    // predicate form so spurious wakeups just re-check instead of barging in.
    // wait releases mtx while blocked, so no deadlock from holding it here
    cv.wait(lock, [partyId] {
        return partyId == currentTurn && available_instances > 0;
    });

    int myInstance = -1;
    for (size_t i = 0; i < instances.size(); i++) {
        if (!instances[i].active) {
            myInstance = (int)i;
            break;
        }
    }
    instances[myInstance].active = true;
    available_instances--;
    // bump the turn now, not after the run - otherwise only one party
    // would ever be inside at a time even with n instances free
    currentTurn++;

    std::cout << "Party " << (partyId + 1) << " entered instance "
              << (myInstance + 1) << "\n";
    printStatus();

    lock.unlock();
    cv.notify_all(); // wake the next ticket holder

    // local engine per thread, sharing one mt19937 would race
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(t1, t2);
    int clearTime = dist(rng);

    // sleeping without the lock, or nobody else could enter meanwhile
    std::this_thread::sleep_for(std::chrono::seconds(clearTime));

    lock.lock();
    instances[myInstance].active = false;
    instances[myInstance].partiesServed++;
    instances[myInstance].totalTimeServed += clearTime;
    available_instances++;

    std::cout << "Party " << (partyId + 1) << " cleared instance "
              << (myInstance + 1) << " in " << clearTime << "s\n";
    printStatus();

    lock.unlock();
    cv.notify_all();
}

int readInt(const std::string &prompt, int minValue) {
    int value;
    while (true) {
        std::cout << prompt;
        if (std::cin >> value && value >= minValue) return value;
        std::cout << "invalid, must be an integer >= " << minValue << "\n";
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
}

int main() {
    int n = readInt("n (max concurrent instances): ", 1);
    int t = readInt("t (tanks in queue): ", 0);
    int h = readInt("h (healers in queue): ", 0);
    int d = readInt("d (dps in queue): ", 0);
    int t1 = readInt("t1 (min clear time, seconds): ", 0);
    int t2;
    while (true) {
        t2 = readInt("t2 (max clear time, seconds): ", 0);
        if (t2 >= t1) break;
        std::cout << "t2 must be >= t1\n";
    }

    instances.assign(n, Instance{});
    available_instances = n;

    int totalParties = std::min(t, std::min(h, d / 3));

    std::vector<std::thread> parties;
    for (int i = 0; i < totalParties; i++) {
        parties.emplace_back(partyRun, i, t1, t2);
    }
    for (auto &p : parties) {
        p.join();
    }

    std::cout << "\n=== Summary ===\n";
    for (size_t i = 0; i < instances.size(); i++) {
        std::cout << "Instance " << (i + 1) << " served "
                  << instances[i].partiesServed << " parties, total time served "
                  << instances[i].totalTimeServed << " seconds\n";
    }
    std::cout << "Total complete parties formed: " << totalParties << "\n";
    std::cout << "Leftover players: " << (t - totalParties) << " tanks, "
              << (h - totalParties) << " healers, "
              << (d - totalParties * 3) << " dps\n";

    return 0;
}
