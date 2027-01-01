"""Exercise the actual line protocol, including flushing before EOF."""
import re
import subprocess
import sys

with subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                      text=True) as cli:
    def command(line, expected="", error=False, prefix=""):
        cli.stdin.write(line + "\n")
        cli.stdin.flush()
        reply = cli.stdout.readline()
        header = ("?" if error else "=") + prefix + " "
        assert reply.startswith(header), (line, reply)
        body = reply[len(header):]
        while True:
            more = cli.stdout.readline()
            assert more, "early EOF"
            if more == "\n":
                break
            body += more
        body = body[:-1]
        if expected is not None:
            assert body == expected, (line, body, expected)
        return body

    command("# ignored\n \t\n17\tprotocol_vers\rion # ok", "2", prefix="17")
    commands = command("list_commands", None).splitlines()
    for name in commands:
        command("known_command " + name, "true")
    command("known_command final_status_list", "false")
    command("final_status_list dead", "unknown command", True)
    command("version","0.2.0-rc.1")
    command("boardsize 9")
    command("komi 6.5")
    command("gp-rules positional forbid")
    command("play BLACK j9")
    command("play b A1")
    command("13 play w J9", "illegal move", True, "13")
    command("boardsize 12", "unacceptable size", True)
    for bad in ("play b I1","play w A0","play w C2x","play r A1","play b",
                "komi nan","komi 1.2x","gp-level 0","gp-budget -1 1","gp-seed 3x"):
        command(bad, "syntax error", True)
    command("gp-rules simple allow", "board not empty", True)
    command("final_score", "cannot score", True)
    command("gp-level 1")
    command("gp-budget 5000 50")
    command("gp-seed 5")
    move = command("genmove W", None)
    assert re.fullmatch("[A-HJ][1-9]",move)
    command("play B "+move, "illegal move", True)
    board = command("showboard", None)
    assert board.count("X")==2 and board.count("O")==1
    command("undo")
    command("genmove w", move)
    command("clear_board")
    command("fixed_handicap 2","C3 G7")
    command("undo","cannot undo",True)
    command("play w pass")
    command("play b PASS")
    command("final_score","B+74.5")
    command("genmove w","cannot generate move",True)
    command("clear_board")
    command("gp-rules simple allow")
    command("gp-budget 0 0")
    assert command("genmove b",None)!="pass"
    command("boardsize 19")
    command("fixed_handicap 3","D4 D16 Q16")
    command("clear_board")
    command("fixed_handicap 9","D4 K4 Q4 D10 K10 Q10 D16 K16 Q16")
    command("clear_board")
    command("play w pass")
    command("play w pass")
    command("play b D4","game finished",True)
    command("final_score","W+6.5")
    command("boardsize 9")
    command("gp-rules simple forbid")
    for center, victim in [(1,"w"),(4,"b"),(7,"w")]:
        for x,y,who in [(0,2,True),(-1,3,True),(1,3,True),(0,4,True),
                        (-1,2,False),(1,2,False),(0,1,False)]:
            c = victim if who else ("w" if victim=="b" else "b")
            command(f"play {c} {'ABCDEFGHJ'[center+x]}{y}")
    for i in range(4096-21):
        command(f"play {'bw'[i%2]} {'BEH'[i%3]}{3 if i%6<3 else 2}")
    command("play w E7","history limit",True)
    command("genmove w","pass")
    command("genmove b","pass")
    assert command("final_score",None)
    command("clear_board")
    command("play b D4")
    # Revisit the old premature pass at ply 63. The exposed top chain can connect.
    command("clear_board")
    command("komi 7.5")
    command("gp-rules positional forbid")
    command("gp-budget 5000 64")
    moves = ("C3 G7 B7 G2 C6 H4 D8 F7 C5 F5 D5 G5 E4 H3 D7 F8 F4 G4 "
             "D3 E5 C2 E7 E8 C4 F3 H7 B5 F2 D4 B4 C7 G3 B2 E2 B3 A4 "
             "F6 E6 D2 G6 A2 H8 A5 E3 A3 D6 A1 H2 H6 H5 J6 J5 C9 J7 "
             "D1 H1 G9 E1 F9 G8 H9 J8").split()
    for i, point in enumerate(moves):
        command(f"play {'bw'[i%2]} {point}")
    command("genmove b","E9")
    command("99 quit",prefix="99")
    assert cli.wait(timeout=5)==0 and not cli.stdout.read()
