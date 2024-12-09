""" precompute the pbox_masks based on the monarch positions """

from make_h_dist_matrix import rnk_of, fil_of

UINT64_MASK = (1 << 64) - 1  # Mask to ensure values are within 64 bits

def uint64(value):
    return value & UINT64_MASK

def pbox_mask(white_monarch_sq, black_monarch_sq):

    white_monarch_fil = fil_of(white_monarch_sq)
    white_monarch_rnk = rnk_of(white_monarch_sq)
    black_monarch_fil = fil_of(black_monarch_sq)
    black_monarch_rnk = rnk_of(black_monarch_sq)

    hi_rnk = max(white_monarch_rnk, black_monarch_rnk)
    lo_rnk = min(white_monarch_rnk, black_monarch_rnk)
    hi_fil = max(white_monarch_fil, black_monarch_fil)
    lo_fil = min(white_monarch_fil, black_monarch_fil)

    row_mask = ((1<<(hi_fil - lo_fil + 1)) - 1) << (7-hi_fil)

    pbox_mask = 0
    for rnk_i in range(lo_rnk, hi_rnk+1):
        pbox_mask |= uint64(row_mask << (rnk_i * 8))

    return pbox_mask

def format_pbox_masks(pbox_masks):
    header = "#include <inttypes.h>"
    str = "static const uint64_t pbox_masks[64][64] = {\n"
    for row in pbox_masks:
        str += "\t{"
        for val in row:
            str += f"{val}ULL, "
        str += "},\n"
    str += "};\n"
    return header + "\n" + str

def main():
    pbox_masks = []
    for white_monarch_sq in range(64):
        cur_row = []
        for black_monarch_sq in range(64):
            cur_row.append(pbox_mask(white_monarch_sq, black_monarch_sq))
        pbox_masks.append(cur_row)

    # write to a new file called pbox_masks.h
    with open("pbox_masks.h", "w") as f:
        f.write(format_pbox_masks(pbox_masks))

if __name__ == "__main__":
    main()