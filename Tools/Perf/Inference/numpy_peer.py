# NumPy's half of the timed pair: the work of run.jet, written as its users would.
import time
import numpy as np

ROWS = 1000


def spread(count, step):
    return ((np.arange(count, dtype=np.int64) * step + 17) % 1009) / 1009.0 - 0.5


def softmax(sums):
    raised = np.exp(sums - sums.max(axis=1, keepdims=True))
    return raised / raised.sum(axis=1, keepdims=True)


inputs = spread(ROWS * 64, 7919).reshape(ROWS, 64)
targets = np.zeros((ROWS, 10))
targets[np.arange(ROWS), np.arange(ROWS) * 7 % 10] = 1.0
vectors = spread(20000 * 64, 7919).reshape(20000, 64)
vectors = vectors / np.linalg.norm(vectors, axis=1, keepdims=True)
best_ms = [1e9, 1e9, 1e9]


def since(at, start):
    best_ms[at] = min(best_ms[at], (time.perf_counter() - start) * 1000)


for _ in range(5):
    w1, b1 = spread(64 * 128, 31).reshape(64, 128) * 0.2, np.zeros(128)
    w2, b2 = spread(128 * 10, 57).reshape(128, 10) * 0.2, np.zeros(10)
    start = time.perf_counter()
    for _ in range(10):
        s1 = inputs @ w1 + b1
        h = np.maximum(s1, 0.0)
        p = softmax(h @ w2 + b2)
        loss = -(targets * np.log(p)).sum() / ROWS
        d2 = (p - targets) / ROWS
        d1 = (d2 @ w2.T) * (s1 > 0.0)
        w2 -= 0.5 * (h.T @ d2)
        b2 -= 0.5 * d2.sum(axis=0)
        w1 -= 0.5 * (inputs.T @ d1)
        b1 -= 0.5 * d1.sum(axis=0)
    since(0, start)

    start = time.perf_counter()
    total = 0.0
    for _ in range(20):
        total += softmax(np.maximum(inputs @ w1 + b1, 0.0) @ w2 + b2)[0, 0]
    since(1, start)

    start = time.perf_counter()
    found = 0.0
    for at in range(20):
        query = spread(64, 101 + at)
        scores = vectors @ (query / np.linalg.norm(query))
        best = np.argsort(-scores, kind="stable")[:10]
        found += scores[best].sum()
    since(2, start)
print(f"loss {round(loss * 1e9)} answer {round(total * 1e9)} scores {round(found * 1e9)}")
print(f"train_ms {best_ms[0]:.3f} run_ms {best_ms[1]:.3f} search_ms {best_ms[2]:.3f}")
