#pragma once

#include "coords.h"

// The board is centered in a ARR_WIDTH x ARR_WIDTH array, with the
// (ample) excess height and width being used for sentinels.
#define ARR_WIDTH 8
#define ARR_SIZE (ARR_WIDTH * ARR_WIDTH)

// Board is BOARD_WIDTH x BOARD_WIDTH
#define BOARD_WIDTH 8
#define FIL_ORIGIN ((ARR_WIDTH - BOARD_WIDTH) / 2)
#define RNK_ORIGIN ((ARR_WIDTH - BOARD_WIDTH) / 2)

// -----------------------------------------------------------------------------
// Pieces
// -----------------------------------------------------------------------------

#define MAX_PAWNS (BOARD_WIDTH * BOARD_WIDTH)  // maximum number of Pawns total
#define MAX_MONARCHS 1  // maximum number of Monarchs per color

#define PIECE_INDEX_BITS 6  // Bitwidth of index returned by piece_index()

typedef enum { EMPTY, PAWN, MONARCH, INVALID } ptype_t;
typedef enum { WHITE = 0, BLACK = 1 } color_t;

typedef struct __attribute__((__packed__)) {
  color_t color : 1;
  ptype_t typ : 2;
  union {
    ordinal_dir_t pawn_ori;
    cardinal_dir_t monarch_ori;
  };
} piece_t;

#define NULL_PIECE ((piece_t){0})

// Board representation is square-centric with sentinels.
//
// https://www.chessprogramming.org/Board_Representation
// https://www.chessprogramming.org/Mailbox
// https://www.chessprogramming.org/10x12_Board

// typedef struct {
//   piece_t pieces[ARR_SIZE];
//   color_t color_to_move;
//   uint64_t zob_key;
//   square_t monarchs[2]; // 0 is the white, 1 is black
// } board_t;

#define MONARCH_POSITION_MASK 0x3F
#define MONARCH_IS_ALIVE_MASK 0x40
// top 1 bit is unused
// 6th bit is monarch ALIVE (1) / DEAD (0)
// lower 6 bits are for position
typedef uint8_t monarch_t;

// for pawns, the 2 directions add sicne they are cardinal directions
// for monarchs, the directions
typedef uint64_t direction_t;

// potential optimization: pieces can only move to their same color
// only 32 valid positions for each piece
typedef struct {
  uint64_t zob_key;
  color_t color_to_move : 1;

  // pawns only
  uint64_t pieces;
  
  // shared
  // north for pawn
  // NE for monarch
  direction_t u;
  // E for pawn
  // SE for monarch
  direction_t v;

  // monarchs only
  // 0 for WHITE 1 for BLACK
  monarch_t monarchs[2];
} board_t;

enum monarch_state { DEAD, ALIVE };
enum monarch_direction { NORTH_M, EAST_M, SOUTH_M, WEST_M };

typedef enum monarch_state monarch_state_t;
typedef enum monarch_direction monarch_direction_t;

monarch_direction_t get_monarch_direction(const board_t* board, color_t c);
__attribute__((always_inline)) monarch_state_t
get_monarch_state(const board_t* board, color_t c);

typedef struct __attribute__((__packed__)) {
  square_t sq;
  bool is_hit : 1;
  cardinal_dir_t beam_dir;
} laser_t;

board_t init_board();
piece_t get_piece_at(const board_t* board, square_t sq);
void set_piece_at(board_t* board, square_t sq, piece_t piece);
__attribute__((always_inline)) void toggle_color_to_move(
    board_t* board);
void check_board_zob(const board_t* board);
 __attribute__((always_inline)) square_t
get_monarch(const board_t* board, color_t c);

 __attribute__((always_inline)) void rotate_piece(piece_t* p,
                                                               rot_t rot);

laser_t get_laser_origin(const board_t* board, color_t c);
void step_laser(const board_t* board, laser_t* laser);

 __attribute__((always_inline)) const char* color_to_str(
    color_t c);
__attribute__((always_inline)) color_t opp_color(color_t c);

#define OFFSET(sq) (63-square_to_index(sq))
#define PIECE_MASK(sq) (1uLL << OFFSET(sq))
#define BLACK_MASK 0x55AA55AA55AA55AA
#define WHITE_MASK (~BLACK_MASK)