// Copyright (c) 2022 MIT License by 6.172 / 6.106 Staff

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define __STDC_FORMAT_MACROS
#include <inttypes.h>

#include "end_game.h"
#include "eval.h"
#include "fen.h"
#include "move_gen.h"
#include "search.h"
#include "tbassert.h"
#include "util.h"
#include "zob.h"

// -----------------------------------------------------------------------------
// Piece getters and setters (including color, ptype, orientation)
// -----------------------------------------------------------------------------

// which color is moving next
color_t color_to_move_of(const position_t* p) {
  if ((p->ply & 1) == 0) {
    return WHITE;
  } else {
    return BLACK;
  }
}

bool move_eq(move_t a, move_t b) {
  return a.rot == b.rot && square_eq(a.from_sq, b.from_sq) &&
         square_eq(a.to_sq, b.to_sq);
}

sortable_move_t make_sortable(move_t mv) {
  sortable_move_t sortable;
  sortable.key = 0;
  sortable.mv = mv;
  return sortable;
}
// -----------------------------------------------------------------------------
// Move getters and setters
// -----------------------------------------------------------------------------

move_t move_of(rot_t rot, square_t from_sq, square_t to_sq) {
  move_t mv;
  mv.rot = rot;
  mv.from_sq = from_sq;
  mv.to_sq = to_sq;
  return mv;
}

// converts a move to string notation for FEN
void move_to_str(move_t mv, char* buf, size_t bufsize) {
  square_t f = mv.from_sq;  // from-square
  square_t t = mv.to_sq;    // to-square
  rot_t r = mv.rot;         // rotation
  const char* orig_buf = buf;

  buf += square_to_str(f, buf, bufsize);
  if (!square_eq(f, t)) {
    square_to_str(t, buf, bufsize - (buf - orig_buf));
  } else {
    switch (r) {
      case NO_ROT:
        square_to_str(t, buf, bufsize - (buf - orig_buf));
        break;
      case RIGHT:
        snprintf(buf, bufsize - (buf - orig_buf), "R");
        break;
      case UTURN:
        snprintf(buf, bufsize - (buf - orig_buf), "U");
        break;
      case LEFT:
        snprintf(buf, bufsize - (buf - orig_buf), "L");
        break;
      default:
        tbassert(false, "Whoa, now.  Whoa, I say.\n");  // Bad, bad, bad
        break;
    }
  }
}

// -----------------------------------------------------------------------------
// Move generation
// -----------------------------------------------------------------------------

// Returns the square of piece that would be zapped by the laser if fired once,
// or 0 if no such piece exists.
//
// p : Current board state.
// c : Color of monarch shooting laser.
square_t fire_laser(const position_t* p, color_t c) {
  laser_t laser = get_laser_origin(&p->board, c);
  while (!square_eq(laser.sq, INVALID_SQUARE) && !laser.is_hit) {
    step_laser(&p->board, &laser);
  }
  return laser.sq;
}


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

#define JUMP_BOUNDARY_N 0xFF00000000000000
#define JUMP_BOUNDARY_S 0x00000000000000FF
#define JUMP_BOUNDARY_E 0x0101010101010101
#define JUMP_BOUNDARY_W 0x8080808080808080

#define JUMP_BOUNDARY_Fwd_N JUMP_BOUNDARY_N
#define JUMP_BOUNDARY_Rgt_N JUMP_BOUNDARY_E
#define JUMP_BOUNDARY_Lft_N JUMP_BOUNDARY_W

#define JUMP_BOUNDARY_Fwd_S JUMP_BOUNDARY_S
#define JUMP_BOUNDARY_Rgt_S JUMP_BOUNDARY_W
#define JUMP_BOUNDARY_Lft_S JUMP_BOUNDARY_E

#define JUMP_BOUNDARY_Fwd_E JUMP_BOUNDARY_E
#define JUMP_BOUNDARY_Lft_E JUMP_BOUNDARY_N
#define JUMP_BOUNDARY_Rgt_E JUMP_BOUNDARY_S

#define JUMP_BOUNDARY_Fwd_W JUMP_BOUNDARY_W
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
      (((pawns_to_move Sft##dir JumpFwd##dir)&(~all_pieces)) RevSft##dir JumpFwd##dir) \
      ) \
    & ( \
      JUMP_BOUNDARY_Lft_##dir \
      | \
      (((pawns_to_move SftLft##dir JumpLft##dir)&(~all_pieces)) RevSftLft##dir JumpLft##dir) \
      ) \
    & ( \
      JUMP_BOUNDARY_Rgt_##dir \
      | \
      (((pawns_to_move SftRgt##dir JumpRgt##dir)&(~all_pieces)) RevSftRgt##dir JumpRgt##dir) \
      ) \
  )



#define CONDITIONALLY_ADD_MOVE(direction, fil_offset, rnk_offset) \
    if ((can_move_##direction >> OFFSET(square_of(fil, rnk))) & 1) { \
        if (fil_offset > 1 || rnk_offset > 1 || fil_offset < -1 || rnk_offset < -1) { \
          VERBOSE_LOG_MOVE(3, "Adding jump: %s\n", move_of(NO_ROT, square_of(fil, rnk), square_of(fil + (fil_offset), rnk + (rnk_offset)))); \
        } \
        sortable_move_list[move_count++] = make_sortable( \
            move_of(NO_ROT, square_of(fil, rnk), square_of(fil + (fil_offset), rnk + (rnk_offset))) \
        ); \
    }

// add monarch on monarch checking
#define CONDITIONALLY_ADD_MONARCH_MOVE(direction, direction_offset, fil_offset, rnk_offset) \
  if ((CAN_MOVE_##direction >> OFFSET(monarch_sq)) & (((~p->board.pieces)>>(OFFSET(monarch_sq) + direction_offset))&1)) { \
          sortable_move_list[move_count++] = make_sortable( \
              move_of(NO_ROT, monarch_sq, square_of(fil_of(monarch_sq) + (fil_offset), rnk_of(monarch_sq) + (rnk_offset))) \
          ); \
      }

// Generate all moves from position p.  Returns number of moves.
//
// https://www.chessprogramming.org/Move_Generation
int generate_all(const position_t* p, sortable_move_t* sortable_move_list) {
  color_t color_to_move = color_to_move_of(p);

  int move_count = 0;

  // diagonal slides
  uint64_t pieces_to_move = p->board.pieces & ((color_to_move)? p->board.colors : ~p->board.colors);
  uint64_t can_move_NW = (((pieces_to_move&CAN_MOVE_W)<<NW_OFFSET) & (~p->board.pieces))>>NW_OFFSET;
  uint64_t can_move_NE = (((pieces_to_move&CAN_MOVE_E)<<NE_OFFSET) & (~p->board.pieces))>>NE_OFFSET;
  uint64_t can_move_SW = (((pieces_to_move&CAN_MOVE_W)>>SW_OFFSET) & (~p->board.pieces))<<SW_OFFSET;
  uint64_t can_move_SE = (((pieces_to_move&CAN_MOVE_E)>>SE_OFFSET) & (~p->board.pieces))<<SE_OFFSET;

  // jumps
  uint64_t pawns_to_move = p->board.pieces & ((color_to_move)? p->board.colors : ~p->board.colors);
  uint64_t enemy_pawns = p->board.pieces ^ pawns_to_move;
  uint64_t all_pieces = p->board.pieces 
    | (1ULL <<OFFSET(get_monarch(&p->board, WHITE)))
    | (1ULL <<OFFSET(get_monarch(&p->board, BLACK)));
  // uint64_t can_jump_N = ((pieces_to_move&CAN_JUMP_N)<<N_OFFSET)&enemy_pawns
  //   & ((pieces_to_move&CAN_JUMP_N)<<N_JUMP_OFFSET)&(~p->board.pieces) // land on empty space
  //   & ((pieces_to_move&CAN_JUMP_N)<<(CARDINAL_1(N_OFFSET)))&(~p->board.pieces) // empty to N
  //   & ((pieces_to_move&CAN_JUMP_N)<<(CARDINAL_2(N_OFFSET)))&(~p->board.pieces) // empty to E
  //   & ((pieces_to_move&CAN_JUMP_N)<<(CARDINAL_3(N_OFFSET)))&(~p->board.pieces); // empty to W
  uint64_t can_move_N = JUMPS(pawns_to_move, enemy_pawns, all_pieces, N);
  uint64_t can_move_S = JUMPS(pawns_to_move, enemy_pawns, all_pieces, S);
  uint64_t can_move_E = JUMPS(pawns_to_move, enemy_pawns, all_pieces, E);
  uint64_t can_move_W = JUMPS(pawns_to_move, enemy_pawns, all_pieces, W);
    
  // loop for pawn moves
  for (coord_t fil = 0; fil < BOARD_WIDTH; fil++) {
    for (coord_t rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      CONDITIONALLY_ADD_MOVE(NE, 1, 1);
      CONDITIONALLY_ADD_MOVE(NW, -1, 1);
      CONDITIONALLY_ADD_MOVE(SE, 1, -1);
      CONDITIONALLY_ADD_MOVE(SW, -1, -1);

      // jumps for pawns only
      CONDITIONALLY_ADD_MOVE(N, 0, 2);
      CONDITIONALLY_ADD_MOVE(S, 0, -2);
      CONDITIONALLY_ADD_MOVE(E, 1, 0);
      CONDITIONALLY_ADD_MOVE(W, -1, 0);

      // rotations
      square_t sq = square_of(fil, rnk);
      if ((pieces_to_move >> OFFSET(sq)) & 1) {
        for (int rot = 1; rot < NUM_ROT; ++rot) {
          tbassert(move_count < MAX_NUM_MOVES, "move_count: %d\n", move_count);
          move_t mv = move_of((rot_t)rot, sq, sq);
          sortable_move_list[move_count++] = make_sortable(mv);
        }
      }
    }
  }

  // null move
  if (!square_eq(fire_laser(p, color_to_move), INVALID_SQUARE)) {
    square_t monarch = get_monarch(&p->board, color_to_move);
    tbassert(get_piece_at(&p->board, monarch).typ == MONARCH,
             "Detected successful laser fire without monarch");
    move_t mv = move_of(NO_ROT, monarch, monarch);
    sortable_move_list[move_count++] = make_sortable(mv);
  }

  VERBOSE_LOG_MOVE_ARR(1, "\nGenerated moves: ", sortable_move_list,

  return move_count;
}

int generate_all_with_color(position_t* p, sortable_move_t* sortable_move_list,
                            color_t color) {
  color_t color_to_move = color_to_move_of(p);
  if (color_to_move != color) {
    p->ply++;
  }

  int num_moves = generate_all(p, sortable_move_list);

  if (color_to_move != color) {
    p->ply--;
  }

  return num_moves;
}

// -----------------------------------------------------------------------------
// Move execution
// -----------------------------------------------------------------------------

void update_victim(position_t* p, square_t sq) {
  VERBOSE_LOG_POSITION(1, "Before:\n", p);
  check_valid_square(sq);

  piece_t piece = get_piece_at(&p->board, sq);
  // remove victim
  p->victims.removed[p->victims.count++] = piece;
  set_piece_at(&p->board, sq, NULL_PIECE);

  check_board_zob(&p->board);
  VERBOSE_LOG_POSITION(1, "After:\n", p);
}

void move_piece(position_t* old, position_t* out, move_t mv) {
  tbassert(!move_eq(mv, NULL_MOVE), "mv was zero.\n");
  VERBOSE_LOG_MOVE(1, "move_piece: %s\n", mv);
  check_board_zob(&old->board);
  VERBOSE_LOG_POSITION(1, "Before:\n", old);

  square_t from_sq = mv.from_sq;
  square_t to_sq = mv.to_sq;
  rot_t rot = mv.rot;
  // char buf[MAX_CHARS_IN_MOVE];
  // square_to_str(from_sq, buf, MAX_CHARS_IN_MOVE);
  // printf("from sq: %s\n", buf);
  // printf("from sq index: %d\n", square_to_index(from_sq));
  // printf("fil of from sq: %d\n", fil_of(from_sq));
  // printf("rank of from sq: %d\n", rnk_of(from_sq));
  // square_to_str(to_sq, buf, MAX_CHARS_IN_MOVE);
  // printf("to sq: %s\n", buf);
  // printf("to sq index: %d\n", square_to_index(to_sq));
  // printf("fil of to sq: %d\n", fil_of(to_sq));
  // printf("rank of to sq: %d\n", rnk_of(to_sq));
  // // rot_to_str(rot, buf, MAX_CHARS_IN_MOVE);
  // printf("rot: %d\n", mv.rot);

  VERBOSE_LOG(1, "move_piece 2:\n");
  VERBOSE_LOG_SQUARE(1, "from_sq: %s\n", from_sq);
  VERBOSE_LOG_SQUARE(1, "to_sq: %s\n", to_sq);
  VERBOSE_LOG_ROT(1, "rot: %s\n", rot);

  *out = *old;

  out->history = old;
  out->last_move = mv;
  out->victims.count = 0;

  check_valid_square(from_sq);
  check_valid_square(to_sq);

  toggle_color_to_move(&out->board);

  piece_t from_piece = get_piece_at(&out->board, from_sq);

  if (!square_eq(to_sq, from_sq)) {  // move, not rotation
    set_piece_at(&out->board, from_sq, NULL_PIECE);
    set_piece_at(&out->board, to_sq, from_piece);

    // if from_sq and to_sq are on the same row or column, it must have jumped
    if (fil_of(from_sq) == fil_of(to_sq) || rnk_of(from_sq) == rnk_of(to_sq)) {
      square_t mid_sq = get_midpoint(from_sq, to_sq);
      tbassert(get_piece_at(&out->board, mid_sq).typ == PAWN,
               "oh no. must jump over another pawn");
      update_victim(out, mid_sq);
    }
  } else {  // rotation
    // remove from_piece from from_sq in hash
    rotate_piece(&from_piece, rot);  // rotate from_piece
    set_piece_at(&out->board, from_sq,
                 from_piece);  // place rotated piece on board
  }

  // Increment ply
  out->ply++;

  check_board_zob(&out->board);
  VERBOSE_LOG_POSITION(1, "After:\n", out);
}

// returns victim pieces (does not mark position as actually played)
void execute_turn(position_t* old, position_t* out, move_t mv,
                  bool mark_as_played) {
  tbassert(!move_eq(mv, NULL_MOVE), "mv was zero.\n");

  // move phase 1 - moving a piece
  move_piece(old, out, mv);
  // display(old);
  // display(out);
  // printf("OLD POSITION: %lx\n", old->board.pieces);
  // printf("NEW POSITION: %lx\n", out->board.pieces);

  // move phase 2 - shooting the laser (s)
  square_t victim_sq = fire_laser(out, color_to_move_of(old));

  if (!square_eq(victim_sq, INVALID_SQUARE)) {
    VERBOSE_LOG_SQUARE(1, "Zapping piece on %s\n", victim_sq);
    // We definitely hit something with the laser.  Remove it from the board.
    update_victim(out, victim_sq);
  }

  if (out->victims.count == 0) {
    // increment ply counter since last victim
    out->nply_since_victim = old->nply_since_victim + 1;
  } else {
    // reset ply counter since last victim
    out->nply_since_victim = 0;
  }

  out->was_played = mark_as_played;
}

// -----------------------------------------------------------------------------
// Move path enumeration (perft)
// -----------------------------------------------------------------------------

// Helper function for do_perft() (for root call, use ply 0).
static uint64_t perft_search(position_t* p, int depth, int ply) {
  uint64_t node_count = 0;
  position_t np;
  sortable_move_t lst[MAX_NUM_MOVES];
  int num_moves;
  int i;

  if (depth == 0) {
    return 1;
  }

  num_moves = generate_all(p, lst);

  if (depth == 1) {
    return num_moves;
  }

  char buf[MAX_CHARS_IN_MOVE];
  
  for (i = 0; i < num_moves; i++) {
    move_t mv = get_move(lst[i]);

    move_to_str(mv, buf, MAX_CHARS_IN_MOVE);

    // // VERBOSE_LOG(1, ("perft_search: %s\n", buf));
    // #ifdef DEBUG
    //   printf("perft_search: %s\n", buf);
    // #endif

    execute_turn(p, &np, mv, false);

    if (is_game_over(&np)) {
      // do not expand further: hit a Monarch
      node_count++;
      continue;
    }
    // printf("ply: %d mov: %s\n", ply, buf);
    uint64_t partialcount = perft_search(&np, depth - 1, ply + 1);
    node_count += partialcount;
  }

  return node_count;
}

// Debugging function to perform a sanity check that the move generator is
// working correctly.  Not a thorough test, but quick.
//
// https://www.chessprogramming.org/Perft
void do_perft(position_t* gme, int depth) {
  for (int d = 0; d <= depth; d++) {
    printf("info perft %2d ", d);
    uint64_t j = perft_search(gme, d, 0);
    printf("%" PRIu64 "\n", j);
  }
}

// -----------------------------------------------------------------------------
// Position display
// -----------------------------------------------------------------------------

void display(const position_t* p) {
  char buf[MAX_CHARS_IN_MOVE];

  printf("info Ply: %d\n", p->ply);
  printf("info Color to move: %s\n", color_to_str(color_to_move_of(p)));

  square_to_str(get_monarch(&p->board, WHITE), buf, MAX_CHARS_IN_MOVE);
  printf("info White Monarch: %s\n", buf);
  square_to_str(get_monarch(&p->board, BLACK), buf, MAX_CHARS_IN_MOVE);
  printf("info Black Monarch: %s\n", buf);
  printf("info");
  for (coord_t rnk = BOARD_WIDTH - 1; rnk >= 0; --rnk) {
    printf("\ninfo %1d ", rnk);
    for (coord_t fil = 0; fil < BOARD_WIDTH; ++fil) {
      square_t sq = square_of(fil, rnk);
      piece_t piece = get_piece_at(&p->board, sq);

      if (piece.typ == EMPTY) {  // empty square
        printf(" --");
      } else if (piece.typ == MONARCH) {
        cardinal_dir_t dir = piece.monarch_ori;
        char direction_char =
            dir.is_file_dir
                ? file_dir_to_char(dir.file_dir, piece.color == WHITE)
                : rank_dir_to_char(dir.rank_dir, piece.color == WHITE);
        printf(" %c%c", direction_char, direction_char);
      } else if (piece.typ == PAWN) {
        ordinal_dir_t dir = piece.pawn_ori;
        printf(" %c%c",
               file_dir_to_char(dir.file_component, piece.color == WHITE),
               rank_dir_to_char(dir.rank_component, piece.color == WHITE));
      } else {
        tbassert(false, "found invalid piece on board\n");
      }
    }
  }

  printf("\ninfo    ");
  for (coord_t fil = 0; fil < BOARD_WIDTH; ++fil) {
    printf(" %c ", 'a' + fil);
  }
  printf("\n");
  printf("DoneDisplay\n");  // DO NOT DELETE THIS LINE!!! It is needed for the
                            // autotester.
  printf("\n");
}

// -----------------------------------------------------------------------------
// Illegal move signalling
// -----------------------------------------------------------------------------

victims_t ILLEGAL() {
  victims_t v;
  v.count = ILLEGAL_ZAPPED;
  return v;
}

bool is_ILLEGAL(victims_t victims) { return (victims.count == ILLEGAL_ZAPPED); }

bool zero_victims(victims_t victims) { return (victims.count == 0); }

bool victim_exists(victims_t victims) { return (victims.count > 0); }
