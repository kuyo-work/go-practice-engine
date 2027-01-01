"""Run three color-swapped pairs through a release GTP executable with unmodified level budgets."""
import subprocess
import sys
import time


def match(size, black, white):
    with subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, text=True) as cli:
        def command(line):
            cli.stdin.write(line + "\n")
            cli.stdin.flush()
            reply = cli.stdout.readline()
            if not reply.startswith("= ") or cli.stdout.readline() != "\n":
                raise RuntimeError((line, reply))
            return reply[2:].strip()

        command(f"boardsize {size}")
        command("clear_board")
        command("gp-seed 480")
        moves = []
        start = time.monotonic()
        for i in range(2 * size * size):
            command(f"gp-level {(black, white)[i % 2]}")
            moves.append(command("genmove " + "bw"[i % 2]))
            if moves[-2:] == ["pass", "pass"]:
                break
        if moves[-2:] != ["pass", "pass"] or moves.index("pass") < size * size // 3:
            raise RuntimeError(("termination", size, moves))
        print(size, black, white, len(moves), round(time.monotonic() - start, 2),
              command("final_score"), " ".join(moves), flush=True)
        command("quit")


for settings in [(9, 3, 1), (9, 1, 3), (13, 1, 2), (13, 2, 1), (19, 1, 2), (19, 2, 1)]:
    match(*settings)
