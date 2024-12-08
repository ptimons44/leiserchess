# Making the precomputed values of h_dist based on the square value (0-63)

"""
rank of the square
"""
def rnk_of(sq):
    return 7 - sq // 8

"""
file of the square
"""
def fil_of(sq):
    return sq % 8

def h_dist(sq_a, sq_b):
    delta_fil = abs(fil_of(sq_a) - fil_of(sq_b))
    delta_rnk = abs(rnk_of(sq_a) - rnk_of(sq_b))
    x = (1.0 / (delta_fil + 1)) + (1.0 / (delta_rnk + 1))
    return x

def format_h_dist(h_dists):
    header = "#include <inttypes.h>"
    str = "static const float h_dist_matrix[64][64] = {\n"
    for row in h_dists:
        str += "\t{"
        for val in row:
            str += f"{val}, "
        str += "},\n"
    str += "};\n"
    return header + "\n" + str

def main():
    h_dists = []
    for sq_a in range(64):
        cur_row = []
        for sq_b in range(64):
            cur_row.append(h_dist(sq_a, sq_b))
        h_dists.append(cur_row)

    # write to a new file called h_dist_matrix.h
    with open("h_dist_matrix.h", "w") as f:
        f.write(format_h_dist(h_dists))


if __name__ == "__main__":
    main()