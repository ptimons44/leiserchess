def compare_gen_moves(p1, p2):
    s1 = set()
    with open(p1) as f1:
        while True:
            line = f1.readline()
            if not line.startswith("Move history: "):
                break
            s1.add(line)
    s2 = set()
    with open(p2) as f2:
        while True:
            line = f2.readline()
            if not line.startswith("Move history: "):
                break
            s2.add(line)
        
    print(len(s2))
    print(len(s1))
    # print("forward diff")
    # print(s2-s1)
    # print("reverse diff")
    # print(s1-s2)
    # print("returning")
    for item in s1:
        if item not in s2:
            print(item)

# print(moves)
# print(expected_moves)
# print("move gen")
compare_gen_moves("..output.txt", "..output2.txt")