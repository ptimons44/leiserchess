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

  // pieces transposed
  uint64_t pieces_transpose;
  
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

static const cardinal_dir_t monarch_ori_table[4] = {
    {.is_file_dir = false, .rank_dir = WEST},  // index 0 (u=0, v=0)
    {.is_file_dir = true, .file_dir = NORTH},  // index 1 (u=0, v=1)
    {.is_file_dir = true, .file_dir = SOUTH},  // index 2 (u=1, v=0)
    {.is_file_dir = false, .rank_dir = EAST},  // index 3 (u=1, v=1)
};

monarch_direction_t get_monarch_direction(const board_t* board, color_t c);
__attribute__((always_inline)) monarch_state_t
get_monarch_state(const board_t* board, color_t c);

typedef struct __attribute__((__packed__)) {
  square_t sq;
  bool is_hit : 1;
  cardinal_dir_t beam_dir;
} laser_t;

board_t init_board();
__attribute__((always_inline)) piece_t get_pawn_piece_at(const board_t* board,
                                                      const square_t sq);

__attribute__((always_inline)) piece_t
get_monarch_piece_at(const board_t* board, const color_t c, const square_t sq);

piece_t get_piece_at(const board_t* board, const square_t sq);
void set_piece_at(board_t* board, square_t sq, piece_t piece);
__attribute__((always_inline)) void toggle_color_to_move(
    board_t* board);
__attribute__((always_inline)) void check_board_zob(const board_t* board);
 __attribute__((always_inline)) square_t
get_monarch(const board_t* board, color_t c);

__attribute__((always_inline)) bool is_color(square_t sq, color_t c);
__attribute__((always_inline)) bool is_pawn(const board_t* board, square_t sq);

 __attribute__((always_inline)) void rotate_piece(piece_t* p,
                                                               rot_t rot);

laser_t get_laser_origin(const board_t* board, color_t c);
__attribute__((always_inline)) void step_laser(const board_t* board, laser_t* laser);
__attribute__((always_inline)) void multi_step_laser(const board_t* board, laser_t* laser);

 __attribute__((always_inline)) const char* color_to_str(
    color_t c);
__attribute__((always_inline)) color_t opp_color(color_t c);

#define OFFSET(sq) (63-square_to_index(sq))
#define PIECE_MASK(sq) (1uLL << OFFSET(sq))
#define BLACK_MASK 0x55AA55AA55AA55AA
#define WHITE_MASK (~BLACK_MASK)


#define NW_OFFSET 9 // use when left shifting
#define NE_OFFSET 7 // use when left shifting
#define SW_OFFSET 7 // use when right shifting
#define SE_OFFSET 9 // use when right shifting

#define N_OFFSET 8  // use when left shifting
#define E_OFFSET 1 // use when right shifting
#define S_OFFSET 8  // use when right shifting
#define W_OFFSET 1 // use when left shifting

#define N_JUMP_OFFSET 16
#define E_JUMP_OFFSET 2
#define S_JUMP_OFFSET 16
#define W_JUMP_OFFSET 2

// can move N and can move S are implicitly defined due to bit over/underflow
#define CAN_MOVE_E 0xFEFEFEFEFEFEFEFE
#define CAN_MOVE_W 0x7F7F7F7F7F7F7F7F

// only used for jump checking
#define CAN_JUMP_N 0x0000FFFFFFFFFFFF
#define CAN_JUMP_S 0xFFFFFFFFFFFF0000
#define CAN_JUMP_E 0xFCFCFCFCFCFCFCFC
#define CAN_JUMP_W 0x3F3F3F3F3F3F3F3F

// only used for monarchs
#define CAN_MOVE_NW 0x005F5F5F5F5F5F5F
#define CAN_MOVE_NE 0x00FEFEFEFEFEFEFE
#define CAN_MOVE_SW 0x5F5F5F5F5F5F5F00
#define CAN_MOVE_SE 0xFEFEFEFEFEFEFE00

// #########
// JUMP CHECKING
// #########
// ordinal shifts are only used for jump checking
#define SftN << // forward, landing, and backward all have the same shift direction
#define RevSftN >>
#define JumpBwdN 8 // square backward of landing must have enemy pawn
#define JumpLandingN 16 // land on this square
#define JumpFwdN 24 // square forward of landing must be clea
#define SftLftN <<
#define RevSftLftN >>
#define JumpLftN 17 // square left of landing must be clear
#define SftRgtN <<
#define RevSftRgtN >>
#define JumpRgtN 15 // square right of landing must be clear

#define SftS >> // forward, landing, and backward all have the same shift direction
#define RevSftS <<
#define JumpBwdS 8 // square backward of landing must have enemy pawn
#define JumpLandingS 16 // land on this square
#define JumpFwdS 24 // square forward of landing must be clea
#define SftLftS >>
#define RevSftLftS <<
#define JumpLftS 17 // square left of landing must be clear
#define SftRgtS >>
#define RevSftRgtS <<
#define JumpRgtS 15 // square right of landing must be clear

#define SftE >> // forward, landing, and backward all have the same shift direction
#define RevSftE <<
#define JumpBwdE 1 // square backward of landing must have enemy pawn
#define JumpLandingE 2 // land on this square
#define JumpFwdE 3 // square forward of landing must be clea
#define SftLftE <<
#define RevSftLftE >>
#define JumpLftE 6 // square left of landing must be clear
#define SftRgtE >>
#define RevSftRgtE <<
#define JumpRgtE 10 // square right of landing must be clear

#define SftW << // forward, landing, and backward all have the same shift direction
#define RevSftW >>
#define JumpBwdW 1 // square backward of landing must have enemy pawn
#define JumpLandingW 2 // land on this square
#define JumpFwdW 3 // square forward of landing must be clea
#define SftLftW >>
#define RevSftLftW <<
#define JumpLftW 6 // square left of landing must be clear
#define SftRgtW <<
#define RevSftRgtW >>
#define JumpRgtW 10 // square right of landing must be clear

// these are only w.r.t L/R squares from the landing square
#define JUMP_BOUNDARY_N 0xFF00000000000000
#define JUMP_BOUNDARY_S 0x00000000000000FF
#define JUMP_BOUNDARY_E 0x0101010101010101
#define JUMP_BOUNDARY_W 0x8080808080808080

#define JUMP_BOUNDARY_Fwd_N 0x0000FF0000000000
#define JUMP_BOUNDARY_Rgt_N JUMP_BOUNDARY_E
#define JUMP_BOUNDARY_Lft_N JUMP_BOUNDARY_W

#define JUMP_BOUNDARY_Fwd_S 0x0000000000FF0000
#define JUMP_BOUNDARY_Rgt_S JUMP_BOUNDARY_W
#define JUMP_BOUNDARY_Lft_S JUMP_BOUNDARY_E

#define JUMP_BOUNDARY_Fwd_E 0x0404040404040404
#define JUMP_BOUNDARY_Lft_E JUMP_BOUNDARY_N
#define JUMP_BOUNDARY_Rgt_E JUMP_BOUNDARY_S

#define JUMP_BOUNDARY_Fwd_W 0x2020202020202020
#define JUMP_BOUNDARY_Lft_W JUMP_BOUNDARY_S
#define JUMP_BOUNDARY_Rgt_W JUMP_BOUNDARY_N


// CAN_JUMP_##dir checks that the jump destination square does not overflow the board 
// check enemy pawn directly in jump direction
// check for empty squares in the 3 directions surrounding jump location
#define JUMPS(pawns_to_move, enemy_pawns, all_pieces, dir) \
  ( \
    ((((pawns_to_move&CAN_JUMP_##dir) Sft##dir JumpBwd##dir)&enemy_pawns) RevSft##dir JumpBwd##dir) \
    & (((pawns_to_move Sft##dir JumpLanding##dir)&(~all_pieces)) RevSft##dir JumpLanding##dir) \
    & ( \
      JUMP_BOUNDARY_Fwd_##dir \
      | \
      (((pawns_to_move Sft##dir JumpFwd##dir)&(~all_pawns)) RevSft##dir JumpFwd##dir) \
      ) \
    & ( \
      JUMP_BOUNDARY_Lft_##dir \
      | \
      (((pawns_to_move SftLft##dir JumpLft##dir)&(~all_pawns)) RevSftLft##dir JumpLft##dir) \
      ) \
    & ( \
      JUMP_BOUNDARY_Rgt_##dir \
      | \
      (((pawns_to_move SftRgt##dir JumpRgt##dir)&(~all_pawns)) RevSftRgt##dir JumpRgt##dir) \
      ) \
  )

// A table-lookup to bit reverse the 8-bit index used to access it
static const uint8_t REVERSE_BYTE[256] = {
    0,  128, 64, 192, 32, 160, 96,  224, 16, 144, 80, 208, 48, 176, 112, 240,
    8,  136, 72, 200, 40, 168, 104, 232, 24, 152, 88, 216, 56, 184, 120, 248,
    4,  132, 68, 196, 36, 164, 100, 228, 20, 148, 84, 212, 52, 180, 116, 244,
    12, 140, 76, 204, 44, 172, 108, 236, 28, 156, 92, 220, 60, 188, 124, 252,
    2,  130, 66, 194, 34, 162, 98,  226, 18, 146, 82, 210, 50, 178, 114, 242,
    10, 138, 74, 202, 42, 170, 106, 234, 26, 154, 90, 218, 58, 186, 122, 250,
    6,  134, 70, 198, 38, 166, 102, 230, 22, 150, 86, 214, 54, 182, 118, 246,
    14, 142, 78, 206, 46, 174, 110, 238, 30, 158, 94, 222, 62, 190, 126, 254,
    1,  129, 65, 193, 33, 161, 97,  225, 17, 145, 81, 209, 49, 177, 113, 241,
    9,  137, 73, 201, 41, 169, 105, 233, 25, 153, 89, 217, 57, 185, 121, 249,
    5,  133, 69, 197, 37, 165, 101, 229, 21, 149, 85, 213, 53, 181, 117, 245,
    13, 141, 77, 205, 45, 173, 109, 237, 29, 157, 93, 221, 61, 189, 125, 253,
    3,  131, 67, 195, 35, 163, 99,  227, 19, 147, 83, 211, 51, 179, 115, 243,
    11, 139, 75, 203, 43, 171, 107, 235, 27, 155, 91, 219, 59, 187, 123, 251,
    7,  135, 71, 199, 39, 167, 103, 231, 23, 151, 87, 215, 55, 183, 119, 247,
    15, 143, 79, 207, 47, 175, 111, 239, 31, 159, 95, 223, 63, 191, 127, 255,
};