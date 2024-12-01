def compare_gen_moves(p1, p2):
    with open(p1) as f1:
        with open(p2) as f2:
            s1 = set()
            s2 = set()
            while True:
                l1 = f1.readline()
                l2 = f2.readline()
                if not (l1.startswith("Move history: ")):
                    print("l1", l1)
                    print("forward diff")
                    print(s2-s1)
                    print("reverse diff")
                    print(s1-s2)
                    if (not (s1-s2)) and (not (s2-s1)):
                        return
                s1.add(l1)
                s2.add(l2)


# print(moves)
# print(expected_moves)
print("move gen")
compare_gen_moves("..output.txt", "..output2.txt")