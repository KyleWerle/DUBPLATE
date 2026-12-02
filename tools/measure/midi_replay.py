"""Two plays in a scenario's MIDI out (midi_out.txt): do they send the same notes?

    py -3.11 tools/measure/midi_replay.py midi_out.txt A B

A play runs from a start (FA) to the next stop (FC); A and B count the plays from 0. Each event's time is taken from its
play's start. The host logs an event at the millisecond its audio block ends, and two plays can start at different points
of a block, so the times may differ by 1 ms; anything else is a difference. Exit 0: the same events in the same order.
"""
import sys


def plays(path):
    out, cur, t0 = [], None, 0
    for line in open(path):
        t, msg = line.split(" ms: ")
        t, msg = int(t), msg.strip()
        if msg.startswith("FA"):
            cur, t0 = [], t
        elif msg.startswith("FC"):
            if cur is not None:
                out.append(cur)
            cur = None
        elif cur is not None:
            cur.append((t - t0, msg))
    return out


def main():
    p = plays(sys.argv[1])
    a, b = p[int(sys.argv[2])], p[int(sys.argv[3])]
    n = min(len(a), len(b))
    for i in range(n):
        if a[i][1] != b[i][1] or abs(a[i][0] - b[i][0]) > 1:
            print("differ at event %d of %d: %s against %s" % (i, n, a[i], b[i]))
            return 1
    if len(a) != len(b):
        print("the same %d events, then one play has %d more" % (n, abs(len(a) - len(b))))
        return 1
    print("the same %d events (%.1f s)" % (n, a[-1][0] / 1000.0 if a else 0.0))
    return 0


if __name__ == "__main__":
    sys.exit(main())
