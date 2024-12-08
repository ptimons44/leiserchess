"""Precompute the manhattan distance between two squares"""

from make_h_dist_matrix import rnk_of, fil_of

def manhattan_dist(sq_a, sq_b):
    delta_fil = abs(fil_of(sq_a) - fil_of(sq_b))
    delta_rnk = abs(rnk_of(sq_a) - rnk_of(sq_b))
    return delta_fil + delta_rnk

def format_manhattan_dist(manhattan_dists):
    header = "#include <inttypes.h>"
    str = "static const int manhattan_dist_matrix[64][64] = {\n"
    for row in manhattan_dists:
        str += "\t{"
        for val in row:
            str += f"{val}, "
        str += "},\n"
    str += "};\n"
    return header + "\n" + str

def main():
    manhattan_dists = []
    for sq_a in range(64):
        cur_row = []
        for sq_b in range(64):
            cur_row.append(manhattan_dist(sq_a, sq_b))
        manhattan_dists.append(cur_row)

    # write to a new file called h_dist_matrix.h
    with open("manhattan_dist_matrix.h", "w") as f:
        f.write(format_manhattan_dist(manhattan_dists))

if __name__ == "__main__":
    main()