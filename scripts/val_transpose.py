TEST_TABLE = [0 for _ in range(64)]
FILE_PATH = ""


def generate_val_transpose():
    """
    Given a value in a 1D array representing a 2D board, this function returns the corresponding value in the transposed board.
    """

    f = open(FILE_PATH, "w")
    table_txt: str = "static const uint8_t SQUARE_VAL_TRANSPOSE[64] = {"

    # Perform loop
    for rank in range(0, 8):
        for file in range(0, 8):
            val = (8 * (7 - rank)) + file
            print(
                f"Rank: {rank}, File: {file}, Val: {val} == Calculated Rank: {7- (val // 8)}, Calculated File: {val % 8}"
            )

            assert rank == 7 - (val // 8) and file == val % 8

            transposed_val = (8 * (7 - file)) + rank
            TEST_TABLE[val] = transposed_val

    for transposed_val in TEST_TABLE:
        table_txt += str(transposed_val) + ", "

    table_txt += "};"
    f.write(table_txt)
    f.close()


if __name__ == "__main__":

    generate_val_transpose()
