#pragma once
#include <inttypes.h>
#include <stdbool.h>
#include <stdlib.h>

// The current representation of a square is just the index into the padded
// board representation
typedef struct __attribute__((__packed__)) {
  uint8_t val : 6;  // TODO: change to uint8_t
  bool is_invalid : 1;
} square_t;

typedef int coord_t;

// square_t may represent an invalid board coordinate. For example, if a
// function that finds the position of a monarch finds that there is no monarch
#define INVALID_SQUARE ((square_t){.val = 0, .is_invalid = 1})

// Directions on the board are represented as a composition of directions that
// run along files (called NORTH and SOUTH) and directions that run along ranks
// (called EAST and WEST). The cardinal directions are parallel to the sides of
// the board (e.g. monarch orientation) while the ordinal directions are at a 45
// degree angle (e.g. pawn orientation).
typedef struct __attribute__((__packed__)) {
  bool is_north : 1;
} file_dir_t;

typedef struct __attribute__((__packed__)) {
  bool is_east : 1;
} rank_dir_t;

typedef struct __attribute__((__packed__)) {
  bool is_file_dir : 1;

  union {  // removing the union will allow us to compress this to 1 byte
           // instead of 2
    file_dir_t file_dir;
    rank_dir_t rank_dir;
  };
} cardinal_dir_t;

typedef struct __attribute__((__packed__)) {
  file_dir_t file_component;
  rank_dir_t rank_component;
} ordinal_dir_t;

#define NORTH ((file_dir_t){.is_north = true})
#define SOUTH ((file_dir_t){.is_north = false})
#define EAST ((rank_dir_t){.is_east = true})
#define WEST ((rank_dir_t){.is_east = false})

#define NUM_DIR 4
#define NUM_ROT 4
typedef enum { NO_ROT, RIGHT, UTURN, LEFT } rot_t;

static const uint8_t SQUARE_VAL_TRANSPOSE[64] = {
    63, 55, 47, 39, 31, 23, 15, 7, 62, 54, 46, 38, 30, 22, 14, 6,
    61, 53, 45, 37, 29, 21, 13, 5, 60, 52, 44, 36, 28, 20, 12, 4,
    59, 51, 43, 35, 27, 19, 11, 3, 58, 50, 42, 34, 26, 18, 10, 2,
    57, 49, 41, 33, 25, 17, 9,  1, 56, 48, 40, 32, 24, 16, 8,  0,
};

__attribute__((always_inline)) square_t square_of(coord_t fil, coord_t rnk);
__attribute__((always_inline)) coord_t fil_of(square_t sq);
__attribute__((always_inline)) coord_t rnk_of(square_t sq);
__attribute__((always_inline)) square_t square_transpose(square_t sq);
__attribute__((always_inline)) uint8_t val_transpose(uint8_t val);
__attribute__((always_inline)) bool square_eq(square_t a, square_t b);

__attribute__((always_inline)) int square_to_str(square_t sq, char* buf, size_t bufsize);
__attribute__((always_inline)) int square_to_index(square_t sq);
__attribute__((always_inline)) square_t get_midpoint(square_t a, square_t b);
__attribute__((always_inline)) void check_square(square_t sq);
__attribute__((always_inline)) void check_valid_square(square_t sq);
__attribute__((always_inline)) cardinal_dir_t cardinal_of_file_dir(file_dir_t dir);
__attribute__((always_inline)) cardinal_dir_t cardinal_of_rank_dir(rank_dir_t dir);
__attribute__((always_inline)) bool cardinal_dir_eq(cardinal_dir_t a, cardinal_dir_t b);

__attribute__((always_inline)) int get_file_offset(file_dir_t dir);
__attribute__((always_inline)) int get_rank_offset(rank_dir_t dir);
__attribute__((always_inline)) square_t take_cardinal_step(square_t sq, cardinal_dir_t step_dir);

__attribute__((always_inline)) rank_dir_t rotate_file_right(file_dir_t dir);
__attribute__((always_inline)) file_dir_t rotate_rank_right(rank_dir_t dir);
__attribute__((always_inline)) cardinal_dir_t rotate_cardinal(cardinal_dir_t dir, rot_t rot);
__attribute__((always_inline)) int cardinal_dir_to_index(cardinal_dir_t dir);
__attribute__((always_inline)) char file_dir_to_char(file_dir_t dir, bool capitalize);

__attribute__((always_inline)) ordinal_dir_t make_ordinal(file_dir_t file_dir, rank_dir_t rank_dir);
__attribute__((always_inline)) bool ordinal_dir_eq(ordinal_dir_t a, ordinal_dir_t b);
__attribute__((always_inline)) square_t take_ordinal_step(square_t sq, ordinal_dir_t step_dir);
__attribute__((always_inline)) ordinal_dir_t rotate_ordinal(ordinal_dir_t dir, rot_t rot);
__attribute__((always_inline)) int ordinal_dir_to_index(ordinal_dir_t dir);
__attribute__((always_inline)) char rank_dir_to_char(rank_dir_t dir, bool capitalize);

__attribute__((always_inline)) cardinal_dir_t reflect(cardinal_dir_t beam_dir, ordinal_dir_t pawn_ori);
