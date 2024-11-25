

def parse_output(path):
    moves = dict()
    with open(path) as f:
        for line in f.readlines():
            if line.startswith("ply: "):
                ply = line.split("ply: ")[1].split(" mov: ")[0].strip()
                mov = line.split(" mov: ")[1].strip()
                if int(ply) == 0:
                    last_move = mov
                    moves[mov] = []
                elif int(ply) == 1:
                    moves[last_move].append(mov)

    return moves

def compare_gen_moves(d1, d2):
    for key in d1:
        if key not in d2:
            print(f"key {key} not in d2")
        forward_diff = set(d1[key]) - set(d2[key])
        reverse_diff = set(d2[key]) - set(d1[key])
        if forward_diff or reverse_diff:
            print(f"key: {key}")
        if forward_diff:
            print(f"forward diff: {forward_diff}")
        if reverse_diff:
            print(f"reverse diff: {reverse_diff}")


moves = parse_output("/home/patricktimons/project4/player/..output.txt")
expected_moves = parse_output("real-output.txt")

# print(moves)
# print(expected_moves)
compare_gen_moves(expected_moves, moves)