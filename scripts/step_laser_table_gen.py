TEST_TABLE = [[0 for _ in range(8)] for _ in range(2**8)]


def bit_reverse(row: int) -> int:
    reversed_row = 0
    for i in range(8):
        reversed_row <<= 1
        reversed_row |= (row >> i) & 1
    return reversed_row


def hit_idx(row: int, monarch_idx: int) -> int:
    """
    Finds the index of the next set bit in `row` after the position `monarch_idx`.

    Args:
        row (int): An integer representing a bitmask where each bit corresponds to a position.
        monarch_idx (int): The current position (bit index) in `row`.

    Returns:
        int: The index of the next set bit after `monarch_idx`. Returns `-1` if there is no such bit.
    """

    reversed_row: int = bit_reverse(row)

    # Check if row is empty or  if there is no monarch at the given location
    if reversed_row == 0 or reversed_row & 1 << monarch_idx == 0:
        return 0xF

    idx: int = monarch_idx + 1
    reversed_row >>= idx

    if reversed_row == 0:
        return 0xF

    while reversed_row % 2 == 0:
        reversed_row >>= 1
        idx += 1

    return idx


def generate_step_laser_table():
    """
    Generates the "step_laser_table.h" header file containing a static constant 2D array `STEP_LASER_TABLE[256][7]`.

    The array is populated by calculating values using the `hit_idx` function for every combination of 8-bit
    rows (from 0 to 255) and monarch indices (from 0 to 6). Each row in the array corresponds to an 8-bit value,
    and each column corresponds to a monarch index. The values in the table are of the
    form hit_idx_going_west << 4 | hit_index_going_east.
    """

    f = open("../player/step_laser_table.h", "w")
    table_txt: str = "static const uint8_t STEP_LASER_TABLE[256][8] = {"

    # Perform loop
    for row in range(0, 2**8):
        table_txt += "{"
        for monarch_idx in range(0, 8):
            NE_val: int = (hit_idx(row, monarch_idx)) & 15
            SW_val: int = hit_idx(bit_reverse(row), 7 - monarch_idx)

            if SW_val != 0xF:
                SW_val = (7 - SW_val) & 15

            table_val: int = NE_val << 4 | SW_val

            # Make sure no values overflow (it shouldn't)
            assert table_val < 256
            assert (table_val >> 4) == NE_val
            assert (table_val & 15) == SW_val

            TEST_TABLE[row][monarch_idx] = table_val
            table_txt += f"{table_val},"
        table_txt = table_txt[:-1]
        table_txt += "},\n"

    table_txt += "};"
    f.write(table_txt)
    f.close()


if __name__ == "__main__":
    # Test hit_idx
    assert hit_idx(0b00000000, 0) == 0xF
    assert hit_idx(0b00010000, 7) == 0xF
    assert hit_idx(0b10000000, 0) == 0xF
    assert hit_idx(0b11000000, 0) == 1
    assert hit_idx(0b10001000, 0) == 4
    assert hit_idx(0b00100001, 2) == 7
    assert hit_idx(0b10100011, 0) == 2
    assert hit_idx(0b00000001, 7) == 0xF

    generate_step_laser_table()

    # Test this forwards...
    assert TEST_TABLE[0b10000000][0] == 0xFF
    assert TEST_TABLE[0b11000000][0] == 0x1F
    assert TEST_TABLE[0b10001000][0] == 0x4F
    assert TEST_TABLE[0b00100001][2] == 0x7F
    assert TEST_TABLE[0b10100011][0] == 0x2F
    assert TEST_TABLE[0b00000001][7] == 0xFF

    # ...and backwards
    assert TEST_TABLE[0b00000001][7] == 0xFF
    assert TEST_TABLE[0b00000011][7] == 0xF6
    assert TEST_TABLE[0b00010001][7] == 0xF3
    assert TEST_TABLE[0b10000100][5] == 0xF0
    assert TEST_TABLE[0b11000101][1] == 0x50
    assert TEST_TABLE[0b10000000][0] == 0xFF

    print("All tests passed!")
