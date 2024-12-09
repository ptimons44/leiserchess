// Copyright (c) 2022 MIT License by 6.172 / 6.106 Staff

#define _POSIX_C_SOURCE 200809L
#include "eval.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

// precomputed values
#include "h_dist_matrix.h"
#include "manhattan_dist_matrix.h"
#include "pbox_masks.h"

#include "move_gen.h"
#include "tbassert.h"
#include "util.h"

// -----------------------------------------------------------------------------
// Evaluation
// -----------------------------------------------------------------------------

typedef struct {
  int32_t inner;
} ev_score_t;  // Static evaluator uses "hi res" values

__attribute__((always_inline)) void update_float(ev_score_t* accumulator,
                                                 float inc) {
  accumulator->inner += (int32_t)(PAWN_EV_VALUE * inc);
}

__attribute__((always_inline)) void update_int(ev_score_t* accumulator,
                                               int inc) {
  accumulator->inner += PAWN_EV_VALUE * inc;
}

__attribute__((always_inline)) void update_ev_score(ev_score_t* accumulator,
                                                    ev_score_t other) {
  accumulator->inner += other.inner;
}

__attribute__((always_inline)) int32_t get(ev_score_t accumulator) {
  return accumulator.inner;
}

__attribute__((always_inline)) ev_score_t apply_weight(ev_score_t accumulator,
                                                       int weight) {
  return (ev_score_t){(int32_t)(((int64_t)accumulator.inner) *
                                ((int64_t)weight) / ((int64_t)WEIGHT_SCALE))};
}

int RANDOMIZE;

int PMAT_weight = WEIGHT_SCALE;
int PDOPP_weight;
int PDMON_weight;
int MFACE_weight;
int MCEDE_weight;
int LCOVERAGE_weight;
int PMID_weight;
int MMID_weight;
int MOVES_weight;
int PSAFE_weight;
int PBLOCK_weight;
int PISO_weight;
int PBOX_weight;

enum heuristics_t {
  PMAT,
  PDOPP,
  PDMON,
  MFACE,
  MCEDE,
  LCOVERAGE,
  PMID,
  MMID,
  PBLOCK,
  PISO,
  PBOX,
  NUM_HEURISTICS
};

// BATMAN NOTE: Rank 1 submission has "PVULN" "MMOB" and "MEDGE" heuristics
char* heuristic_strs[NUM_HEURISTICS] = {
    "PMAT", "PDOPP", "PDMON",  "MFACE", "MCEDE", "LCOVERAGE",
    "PMID", "MMID",  "PBLOCK", "PISO",  "PBOX",
}; 

// Heuristics for static evaluation - described in the leiserchess codewalk
// slides

__attribute__((always_inline)) float mface_pair(coord_t fil, coord_t rnk, piece_t piece, square_t opp_sq) {
  int bonus = 0;
  int delta_fil = fil_of(opp_sq) - fil;
  int delta_rnk = rnk_of(opp_sq) - rnk;
  if (piece.monarch_ori.is_file_dir) {
    bonus = piece.monarch_ori.file_dir.is_north ? delta_rnk : -delta_rnk;
  } else {
    bonus = piece.monarch_ori.rank_dir.is_east ? delta_fil : -delta_fil;
  }
  return ((float)bonus) / (abs(delta_rnk) + abs(delta_fil));
}

// OLD --> ONLY USED IN OLD_EVAL TO VERIFY CORRECT CALCULATIONS
// MFACE heuristic: bonus (or penalty) for Monarch facing toward the other
// Monarch
float mface(position_t* p, coord_t fil, coord_t rnk) {
  square_t sq = square_of(fil, rnk); // BATMAN NOTE: seems like this does not need to be recomputed
  piece_t piece = get_piece_at(&p->board, sq); // BATMAN NOTE: seems like this also does not need to be recomputed
  color_t c = piece.color;
  float total = 0;
  square_t opp_sq = get_monarch(&p->board, opp_color(c)); // get the position of the monarch // BATMAN NOTE: Can compute once before the call to this cuntion
  // tbassert(opp_sq.val != INVALID_SQUARE.val, "opp_sq: %d\n", opp_sq.val);
  // BATMAN NOTE: You literally do not need to call this function if the opposite monarch is not alive.
  if (get_piece_at(&p->board, opp_sq).typ == MONARCH) { // BATMAN NOTE: can just switch to an alive check. Don't need to also recompute the piece
    total += mface_pair(fil, rnk, piece, opp_sq);
  }
  return total;
}

// MFACE heuristic: bonus (or penalty) for Monarch facing toward the other
// Monarch
// Assumes that the opposite monarch IS ALIVE. Must be true!!!!!
__attribute__((always_inline)) float fast_mface(coord_t fil, coord_t rnk,
                                                piece_t monarch_piece,
                                                square_t opp_monarch_sq) {
  return mface_pair(fil, rnk, monarch_piece, opp_monarch_sq);
}

__attribute__((always_inline)) float mcede_pair(coord_t fil, coord_t rnk, square_t opp_sq) {
  int delta_fil = fil_of(opp_sq) - fil;
  int delta_rnk = rnk_of(opp_sq) - rnk;
  int penalty = 0;
  if (delta_fil >= 0 && delta_rnk >= 0) {  // NE quadrant
    penalty = (BOARD_WIDTH - fil) * (BOARD_WIDTH - rnk);
  } else if (delta_fil >= 0 && delta_rnk <= 0) {  // SE quadrant
    penalty = (BOARD_WIDTH - fil) * (rnk + 1);
  } else if (delta_fil <= 0 && delta_rnk <= 0) {  // SW quadrant
    penalty = (fil + 1) * (rnk + 1);
  } else if (delta_fil <= 0 && delta_rnk >= 0) {  // NW quadrant
    penalty = (fil + 1) * (BOARD_WIDTH - rnk);
  } else {
    tbassert(false,
             "You need some direction in life!\n");  // Shouldn't happen.
  }
  return ((float)penalty) / (BOARD_WIDTH * BOARD_WIDTH);
}

// OLD --> ONLY USED IN OLD_EVAL TO VERIFY CORRECT CALCULATIONS
// MCEDE heuristic: penalty for ceding opp Monarch room to move.
float mcede(position_t* p, coord_t fil, coord_t rnk) {
  piece_t piece = get_piece_at(&p->board, square_of(fil, rnk)); // BATMAN NOTE: Do not need to recompute this
  color_t c = piece.color;
  float total = 0;
  tbassert(piece.typ == MONARCH, "piece.typ = %d\n", piece.typ);

  square_t opp_sq = get_monarch(&p->board, opp_color(c)); // BATMAN NOTE: Can precompute this once in monarch switch
  if (get_piece_at(&p->board, opp_sq).typ == MONARCH) { // BATMAN NOTE: Deal with better alive check
    total += mcede_pair(fil, rnk, opp_sq);
  }
  return total;
}

// MCEDE heuristic: penalty for ceding opp Monarch room to move.
// Assumes that the opposite monarch IS ALIVE. Must be true!!!!
__attribute__((always_inline)) float fast_mcede(coord_t fil, coord_t rnk,
                                                square_t opp_monarch_sq) {
  return mcede_pair(fil, rnk, opp_monarch_sq);
}

// Marks the path/line-of-sight of the laser until it hits a piece or goes off
// the board.
// Increment for each time you touch a square with the laser
//
// p : Current board state.
// c : Color of monarch shooting laser.
// laser_map : End result will be stored here. Every square on the
//             path of the laser is marked with mark_mask.
// mark_mask : What each square is marked with.
void add_laser_path(position_t* p, color_t c, float* laser_map) {
  laser_t laser = get_laser_origin(&p->board, c);
  int length = 1;
  while (!square_eq(laser.sq, INVALID_SQUARE) && !laser.is_hit) {
    step_laser(&p->board, &laser);
    // set laser map to min
    if (laser_map[square_to_index(laser.sq)] > length) {
      laser_map[square_to_index(laser.sq)] = length;
    }
    length++;
  }
}

__attribute__((always_inline)) float mult_dist(square_t a, square_t b) {
  float delta_fil = abs(fil_of(a) - fil_of(b));
  float delta_rnk = abs(rnk_of(a) - rnk_of(b));
  if (delta_fil == 0 && delta_rnk == 0) {
    return 2;
  }
  float x = (1 / (delta_fil + 1)) * (1 / (delta_rnk + 1));
  return x;
}
__attribute__((always_inline)) float mult_dist_coord(int fil, int rnk, square_t sq) {
  float delta_fil = abs(fil - fil_of(sq));
  float delta_rnk = abs(rnk - rnk_of(sq));
  if (delta_fil == 0 && delta_rnk == 0) {
    return 2;
  }
  float x = (1 / (delta_fil + 1)) * (1 / (delta_rnk + 1));
  return x;
}

// OLD VERSION FOR OLD EVAL
// Manhattan distance
__attribute__((always_inline)) int old_manhattan_dist(square_t a, square_t b) {
  int delta_fil = abs(fil_of(a) - fil_of(b));
  int delta_rnk = abs(rnk_of(a) - rnk_of(b));
  return delta_fil + delta_rnk;
}

// Manhattan distance
__attribute__((always_inline)) int manhattan_dist(square_t a, square_t b) {
  int delta_fil = abs(fil_of(a) - fil_of(b));
  int delta_rnk = abs(rnk_of(a) - rnk_of(b));
  return delta_fil + delta_rnk;
}


// OLD VERSION FOR OLD EVAL
__attribute__((always_inline)) float old_laser_coverage(position_t* p, color_t color) {
  position_t np;
  sortable_move_t moves[MAX_NUM_MOVES];
  int num_moves = generate_all_with_color(p, moves, color);
  int i;

  float coverage_map[ARR_SIZE];

  // initialization
  for (int i = 0; i < ARR_SIZE; ++i) {
    coverage_map[i] = FLT_MAX;
  }

  // increment laser path for each possible move
  for (i = 0; i < num_moves; i++) {
    move_t mv = get_move(moves[i]);
    move_piece(p, &np, mv);                    // make the move
    add_laser_path(&np, color, coverage_map);  // increment laser path
  }

  // initialize coverage map
  float result = 0;

  // get square of monarch
  square_t monarch_sq = get_monarch(&p->board, color);
  // get square of opposing monarch
  square_t opp_monarch_sq = get_monarch(&p->board, opp_color(color));
  if (get_monarch_state(&p->board, color) &&
      get_monarch_state(&p->board, opp_color(color))) {
    // add in everything on board
    for (coord_t fil = 0; fil < BOARD_WIDTH; ++fil) {
      for (coord_t rnk = 0; rnk < BOARD_WIDTH; ++rnk) {
        square_t sq = square_of(fil, rnk);
        if (coverage_map[square_to_index(sq)] < FLT_MAX) {
          tbassert(mult_dist(sq, opp_monarch_sq) > 0,
                   "mult_distance must be positive");
          result += (((old_manhattan_dist(monarch_sq, sq)) /
                      (coverage_map[square_to_index(sq)]))) *
                    mult_dist(sq, opp_monarch_sq);
        }
      }
    }
  }

  // add in off-board weights
  // add in top row
  if (get_monarch_state(&p->board, opp_color(color))) {
    coord_t rnk = -1;
    coord_t fil;
    for (fil = -1; fil < BOARD_WIDTH + 1; fil++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }
    // add in bottom row
    rnk = BOARD_WIDTH;
    for (fil = -1; fil < BOARD_WIDTH + 1; fil++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }

    // add in left col (minus top and bottom)
    fil = -1;
    for (rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }

    // add in right col (minus top and bottom)
    fil = BOARD_WIDTH;
    for (rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }
  }

  return result;
}

// BATMAN NOTE TODO: Test using laser coverage versus not. Also optimize this.
__attribute__((always_inline)) float laser_coverage(position_t* p, color_t color) {
  position_t np;
  sortable_move_t moves[MAX_NUM_MOVES];
  int num_moves = generate_all_with_color(p, moves, color);
  int i;

  float coverage_map[ARR_SIZE];

  // initialization
  for (int i = 0; i < ARR_SIZE; ++i) {
    coverage_map[i] = FLT_MAX;
  }

  // increment laser path for each possible move
  for (i = 0; i < num_moves; i++) {
    move_t mv = get_move(moves[i]);
    move_piece(p, &np, mv);                    // make the move
    add_laser_path(&np, color, coverage_map);  // increment laser path
  }

  // initialize coverage map
  float result = 0;

  // get square of monarch
  square_t monarch_sq = get_monarch(&p->board, color);
  // get square of opposing monarch
  square_t opp_monarch_sq = get_monarch(&p->board, opp_color(color));
  if (get_monarch_state(&p->board, color) &&
      get_monarch_state(&p->board, opp_color(color))) {
    // add in everything on board
    for (coord_t fil = 0; fil < BOARD_WIDTH; ++fil) {
      for (coord_t rnk = 0; rnk < BOARD_WIDTH; ++rnk) {
        square_t sq = square_of(fil, rnk);
        if (coverage_map[square_to_index(sq)] < FLT_MAX) {
          tbassert(mult_dist(sq, opp_monarch_sq) > 0,
                   "mult_distance must be positive");
          result += (((manhattan_dist(monarch_sq, sq)) /
                      (coverage_map[square_to_index(sq)]))) *
                    mult_dist(sq, opp_monarch_sq);
        }
      }
    }
  }

  // add in off-board weights
  // add in top row
  if (get_monarch_state(&p->board, opp_color(color))) {
    coord_t rnk = -1;
    coord_t fil;
    for (fil = -1; fil < BOARD_WIDTH + 1; fil++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }
    // add in bottom row
    rnk = BOARD_WIDTH;
    for (fil = -1; fil < BOARD_WIDTH + 1; fil++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }

    // add in left col (minus top and bottom)
    fil = -1;
    for (rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }

    // add in right col (minus top and bottom)
    fil = BOARD_WIDTH;
    for (rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      result += mult_dist_coord(fil, rnk, opp_monarch_sq);
    }
  }

  return result;
}

// Harmonic-ish distance: 1/(|dx|+1) + 1/(|dy|+1)
__attribute__((always_inline)) float h_dist(square_t a, square_t b) {
  int delta_fil = abs(fil_of(a) - fil_of(b));
  int delta_rnk = abs(rnk_of(a) - rnk_of(b));
  float x = (1.0 / (delta_fil + 1)) + (1.0 / (delta_rnk + 1));
  return x;
}

__attribute__((always_inline)) int old_get_centrality(coord_t fil, coord_t rnk) {
  int centrality = 0;
  if (rnk < BOARD_WIDTH - 1 - rnk) {
    centrality += rnk;
  } else {
    centrality += BOARD_WIDTH - 1 - rnk;
  }
  if (fil < BOARD_WIDTH - 1 - fil) {
    centrality += fil;
  } else {
    centrality += BOARD_WIDTH - 1 - fil;
  }
  return centrality;
}

// PBOX hueristic calculation. Updates the score based on the pbox
__attribute__((always_inline)) void pbox(ev_score_t score[2][NUM_HEURISTICS], uint64_t pieces, square_t white_monarch, square_t black_monarch) {
  uint64_t pbox_mask = pbox_masks[white_monarch.val][black_monarch.val];

  uint64_t pbox_masked_pawns = pieces & pbox_mask;
  uint64_t white_pbox_masked_pawns = pbox_masked_pawns & WHITE_MASK;
  uint64_t black_pbox_masked_pawns = pbox_masked_pawns & BLACK_MASK;

  update_int(&score[WHITE][PBOX], __builtin_popcountll(white_pbox_masked_pawns));
  update_int(&score[BLACK][PBOX], __builtin_popcountll(black_pbox_masked_pawns));

  return;
}

__attribute__((always_inline)) int get_centrality(coord_t fil, coord_t rnk) {
  const int centraility[] = {0, 1, 2, 3, 3, 2, 1, 0};
  return centraility[fil] + centraility[rnk];
}

__attribute((always_inline)) void get_centrality_all_pieces(ev_score_t score[2][NUM_HEURISTICS], uint64_t pieces) {
  #define CENTRALITY_MASK_LVL_1 0x7EFFFFFFFFFFFF7E
  #define CENTRALITY_MASK_LVL_2 0x3C7EFFFFFFFF7E3C
  #define CENTRALITY_MASK_LVL_3 0x183C7EFFFF7E3C18
  #define CENTRALITY_MASK_LVL_4 0x00183C7E7E3C1800
  #define CENTRALITY_MASK_LVL_5 0x0000183C3C180000
  #define CENTRALITY_MASK_LVL_6 0x0000001818000000

  uint64_t white_pawns = pieces & WHITE_MASK;
  uint64_t black_pawns = pieces & BLACK_MASK;

  int pmid_white = __builtin_popcountll(white_pawns & CENTRALITY_MASK_LVL_1) 
    + __builtin_popcountll(white_pawns & CENTRALITY_MASK_LVL_2) 
    + __builtin_popcountll(white_pawns & CENTRALITY_MASK_LVL_3)
    + __builtin_popcountll(white_pawns & CENTRALITY_MASK_LVL_4)
    + __builtin_popcountll(white_pawns & CENTRALITY_MASK_LVL_5)
    + __builtin_popcountll(white_pawns & CENTRALITY_MASK_LVL_6);

  int pmid_black = __builtin_popcountll(black_pawns & CENTRALITY_MASK_LVL_1) 
    + __builtin_popcountll(black_pawns & CENTRALITY_MASK_LVL_2) 
    + __builtin_popcountll(black_pawns & CENTRALITY_MASK_LVL_3)
    + __builtin_popcountll(black_pawns & CENTRALITY_MASK_LVL_4)
    + __builtin_popcountll(black_pawns & CENTRALITY_MASK_LVL_5)
    + __builtin_popcountll(black_pawns & CENTRALITY_MASK_LVL_6);

  update_int(&score[WHITE][PMID], pmid_white);
  update_int(&score[BLACK][PMID], pmid_black);

  return;
}

// Static evaluation.  Returns score
score_t old_eval(position_t* p, bool verbose) {
  // seed rand_r with a value of 1, as per
  // https://linux.die.net/man/3/rand_r
  static __thread unsigned int seed = 1;
  // verbose = true: print out components of score
  ev_score_t score[2][NUM_HEURISTICS] = {0};
  char sq_str[MAX_CHARS_IN_MOVE];
  for (coord_t fil = 0; fil < BOARD_WIDTH; fil++) {
    for (coord_t rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      square_t sq = square_of(fil, rnk);
      piece_t piece = get_piece_at(&p->board, sq);
      color_t c = piece.color;
      if (verbose) {
        square_to_str(sq, sq_str, MAX_CHARS_IN_MOVE);
      }
      int centrality = old_get_centrality(fil, rnk);
      switch (piece.typ) {
        case EMPTY:
          break;
        case PAWN: {
          // PMATerial heuristic: Bonus for each Pawn
          update_int(&score[c][PMAT], 1);
          if (verbose) {
            printf("PMATerial bonus for %s Pawn on %s\n", color_to_str(c),
                   sq_str);
          }
          // Pawn Distance to MONarch heuristic: sum of harmonic distance of
          // player's pieces to their monarch
          if (!square_eq(get_monarch(&p->board, c), INVALID_SQUARE)) {
            float prox_bonus = h_dist(sq, get_monarch(&p->board, c));
            update_float(&score[c][PDMON], prox_bonus);
            if (verbose) {
              printf("PDMON bonus %.2f for %s Pawn on %s\n", prox_bonus,
                     color_to_str(c), sq_str);
            }
          }
          // Pawn Distance to OPPonent heuristic: sum of harmonic distance of
          // player's pieces to opp monarch
          if (!square_eq(get_monarch(&p->board, opp_color(c)),
                         INVALID_SQUARE)) {
            float prox_bonus = h_dist(sq, get_monarch(&p->board, opp_color(c)));
            update_float(&score[c][PDOPP], prox_bonus);
            if (verbose) {
              printf("PDMON bonus %.2f for %s Pawn on %s\n", prox_bonus,
                     color_to_str(c), sq_str);
            }
          }
          // PMID heuristic: Pawns should try to be close to the center of
          // the board to maximize usefulness
          update_float(&score[c][PMID], centrality);
          if (verbose) {
            printf("PMID bonus %d for %s Pawn on %s\n", centrality,
                   color_to_str(c), sq_str);
          }
          // PBLOCK heuristic: number of potential jumps that are blocked by the
          // pawn touch rule
          int blocked_squares = 0;
          cardinal_dir_t cardinals[] = {
              cardinal_of_file_dir(NORTH), cardinal_of_file_dir(SOUTH),
              cardinal_of_rank_dir(EAST), cardinal_of_rank_dir(WEST)};
          for (int jump_dir = 0; jump_dir < (int)COUNT_OF(cardinals);
               jump_dir++) {
            square_t dest = take_cardinal_step(sq, cardinals[jump_dir]);
            for (int adjacent_dir = 0; adjacent_dir < (int)COUNT_OF(cardinals);
                 adjacent_dir++) {
              square_t adjacent =
                  take_cardinal_step(dest, cardinals[adjacent_dir]);
              if (!square_eq(adjacent, sq) &&
                  get_piece_at(&p->board, adjacent).typ == PAWN &&
                  get_piece_at(&p->board, adjacent).color == c) {
                blocked_squares++;
                break;
              }
            }
          }
          update_int(&score[c][PBLOCK], blocked_squares);
          // PISO heuristic: number of pawns that are not protected in any way
          // by another pawn
          if (blocked_squares == 0) {
            update_int(&score[c][PISO], -1);
          }
          // PBOX heuristic: number of pawns in bounding box containing both
          // monarchs
          square_t white_monarch = get_monarch(&p->board, WHITE);
          square_t black_monarch = get_monarch(&p->board, BLACK);
          if (!square_eq(white_monarch, INVALID_SQUARE) &&
              !square_eq(black_monarch, INVALID_SQUARE)) {
            if ((rnk_of(sq) <= rnk_of(white_monarch) ||
                 rnk_of(sq) <= rnk_of(black_monarch)) &&
                (rnk_of(sq) >= rnk_of(white_monarch) ||
                 rnk_of(sq) >= rnk_of(black_monarch)) &&
                (fil_of(sq) <= fil_of(white_monarch) ||
                 fil_of(sq) <= fil_of(black_monarch)) &&
                (fil_of(sq) >= fil_of(white_monarch) ||
                 fil_of(sq) >= fil_of(black_monarch))) {
              update_int(&score[c][PBOX], 1);
            }
          }
          break;
        }
        case MONARCH: {
          // MFACE heuristic
          float kface_bonus = mface(p, fil, rnk);
          update_float(&score[c][MFACE], kface_bonus);
          if (verbose) {
            printf("MFACE bonus %.2f for %s Monarch on %s\n", kface_bonus,
                   color_to_str(c), sq_str);
          }
          // MCEDE heuristic
          float penalty = mcede(p, fil, rnk);
          update_float(&score[c][MCEDE], penalty);
          if (verbose) {
            printf("MCEDE penalty %.2f for %s Monarch on %s\n", penalty,
                   color_to_str(c), sq_str);
          }
          // MMID heuristic
          update_int(&score[c][MMID], centrality);
          if (verbose) {
            printf("MMID bonus %d for %s Monarch on %s\n", centrality,
                   color_to_str(c), sq_str);
          }
          break;
        }
        case INVALID:
          break;
        default:
          tbassert(false, "Jose says: no way!\n");  // No way, Jose!
      }
    }
  }
  // LASER_COVERAGE heuristic
  // update_float(&score[WHITE][LCOVERAGE], old_laser_coverage(p, WHITE));
  // update_float(&score[BLACK][LCOVERAGE], old_laser_coverage(p, BLACK));

  int weights[NUM_HEURISTICS] = {PMAT_weight,  PDOPP_weight, PDMON_weight,
                                 MFACE_weight, MCEDE_weight, LCOVERAGE_weight,
                                 PMID_weight,  MMID_weight,  PBLOCK_weight,
                                 PISO_weight,  PBOX_weight};
  ev_score_t total_score[2] = {0};
  for (color_t c = 0; c <= 1; c++) {
    for (int i = 0; i < NUM_HEURISTICS; i++) {
      ev_score_t bonus = apply_weight(score[c][i], weights[i]);
      if (verbose) {
        printf("Total %s score of %d for %s\n", heuristic_strs[i],
               get(score[c][i]), color_to_str(c));
      }
      update_ev_score(&total_score[c], bonus);
      if (verbose) {
        printf("Final %s contribution of %d for %s\n", heuristic_strs[i],
               get(bonus), color_to_str(c));
      }
    }
  }
  int32_t tot = get(total_score[WHITE]) - get(total_score[BLACK]);
  if (RANDOMIZE) {
    int z = rand_r(&seed) % (RANDOMIZE * 2 + 1);
    int randomness = z - RANDOMIZE;
    tot = tot + randomness;
    if (verbose) {
      printf("Randomness of %d added\n",
             randomness * (1 - 2 * color_to_move_of(p)));
    }
  }
  if (color_to_move_of(p) == BLACK) {
    tot = -tot;
  }
  return tot / EV_SCORE_RATIO;
}

// Static evaluation.  Returns score
// BATMAN NOTE: Is this verbose check compiling into assembly? Seems like this would be a needless slowdown.
score_t eval(position_t* p, bool verbose) {
  // seed rand_r with a value of 1, as per
  // https://linux.die.net/man/3/rand_r
  static __thread unsigned int seed = 1;
  // verbose = true: print out components of score
  ev_score_t score[2][NUM_HEURISTICS] = {0};
  char sq_str[MAX_CHARS_IN_MOVE];
  char white_monarch_str[MAX_CHARS_IN_MOVE];
  char black_monarch_str[MAX_CHARS_IN_MOVE];

  // BATMAN NOTE: Could define a get_pawn_at or get_monarch_at to remove the additional checks

  // MONARCH CALCULATIONS
  // BATMAN NOTE: Also note that both monarchs will be on the board like 99% of the time. Useful for analysing logic and 
  // which conditionals will happen.

  square_t white_monarch = get_monarch(&p->board, WHITE);
  square_t black_monarch = get_monarch(&p->board, BLACK);


  bool white_monarch_alive = !square_eq(white_monarch, INVALID_SQUARE);
  // BATMAN NOTE: These lines do not correspond to old_eval. IF YOU TEST TO END GAME, THIS WILL FAIL.
  if (!white_monarch_alive) {
    return INT16_MIN;
  }
  bool black_monarch_alive = !square_eq(black_monarch, INVALID_SQUARE);
  if (!black_monarch_alive) {
    return INT16_MAX;
  }
  
  // BN: Only if both monarchs are alive do you need to do the MFACE and MCEDE calculations
  // BN: If one alive, just do the centrality calculation

  coord_t white_rnk = -1;
  coord_t white_fil = -1;

  coord_t black_rnk = -1;
  coord_t black_fil = -1;

  float white_kface_bonus = 0;
  float white_penalty = 0;
  int white_centrality = 0;

  float black_kface_bonus = 0;
  float black_penalty = 0;
  int black_centrality = 0;

  // BATMAN NOTE: You can eventually parallelize the white and black calculations.
  piece_t white_monarch_piece =
      get_monarch_piece_at(&p->board, WHITE, white_monarch);

  piece_t black_monarch_piece =
      get_monarch_piece_at(&p->board, BLACK, black_monarch);
  

  white_rnk = rnk_of(white_monarch); 
  white_fil = fil_of(white_monarch); 

  black_rnk = rnk_of(black_monarch); 
  black_fil = fil_of(black_monarch); 

  // Calculate for white monarch
  // MFACE heuristic
  white_kface_bonus = fast_mface(white_fil, white_rnk, white_monarch_piece, black_monarch);
  update_float(&score[WHITE][MFACE], white_kface_bonus);

  // MCEDE heuristic
  white_penalty = fast_mcede(white_fil, white_rnk, black_monarch);
  update_float(&score[WHITE][MCEDE], white_penalty);

  // MMID heuristic: Centrality
  white_centrality = get_centrality(white_fil, white_rnk);
  update_int(&score[WHITE][MMID], white_centrality);

  // Calculate for black monarch
  // MFACE heuristic
  black_kface_bonus = fast_mface(black_fil, black_rnk, black_monarch_piece, white_monarch);
  update_float(&score[BLACK][MFACE], black_kface_bonus);

  // MCEDE heuristic
  black_penalty = fast_mcede(black_fil, black_rnk, white_monarch);
  update_float(&score[BLACK][MCEDE], black_penalty);

  // MMID heuristic: Centrality
  black_centrality = get_centrality(black_fil, black_rnk);
  update_int(&score[BLACK][MMID], black_centrality);
  
  if (verbose) {
    square_to_str(white_monarch, white_monarch_str, MAX_CHARS_IN_MOVE); // BATMAN NOTE: DO WE NEED THIS?
    square_to_str(black_monarch, black_monarch_str, MAX_CHARS_IN_MOVE); // BATMAN NOTE: DO WE NEED THIS?
    printf("MFACE bonus %.2f for %s Monarch on %s\n", white_kface_bonus,
            color_to_str(WHITE), white_monarch_str);
    printf("MCEDE penalty %.2f for %s Monarch on %s\n", white_penalty,
            color_to_str(WHITE), white_monarch_str);
    printf("MFACE bonus %.2f for %s Monarch on %s\n", black_kface_bonus,
            color_to_str(BLACK), black_monarch_str);
    printf("MCEDE penalty %.2f for %s Monarch on %s\n", black_penalty,
            color_to_str(BLACK), black_monarch_str);
    printf("MMID bonus %d for %s Monarch on %s\n", white_centrality,
            color_to_str(WHITE), white_monarch_str);
    printf("MMID bonus %d for %s Monarch on %s\n", black_centrality,
            color_to_str(BLACK), black_monarch_str);
  }

  // PMAT heuristic done outside loop
  uint64_t current_pawns = (*(&p->board)).pieces;
  uint64_t white_pawns = current_pawns & WHITE_MASK;
  uint64_t black_pawns = current_pawns & BLACK_MASK;
  update_int(&score[WHITE][PMAT], __builtin_popcountll(white_pawns));
  update_int(&score[BLACK][PMAT], __builtin_popcountll(black_pawns));

  // PBOX heuristic: number of pawns in bounding box containing both
  // monarchs
  pbox(score, current_pawns, white_monarch, black_monarch);

  // PMID heuristic: Pawns should try to be close to the center of
  // the board to maximize usefulness
  get_centrality_all_pieces(score, current_pawns);

  while (current_pawns) {
    // Get lsb
    uint64_t next_pawn = current_pawns & -current_pawns;
    uint32_t position = 63 - (uint32_t)__builtin_ctzll(next_pawn); // got to do 63 - because we are going backwards

    // calculate needed info about pawn
    square_t sq = (square_t){.val=position}; 
    // coord_t fil = fil_of(sq);
    // coord_t rnk = rnk_of(sq);

    color_t c = is_color(sq, WHITE) ? WHITE : BLACK;
        
    if (verbose) {
      square_to_str(sq, sq_str, MAX_CHARS_IN_MOVE);
    }

    // PMATerial heuristic: Bonus for each Pawn
    // update_int(&score[c][PMAT], 1);
    // if (verbose) {
    //   printf("PMATerial bonus for %s Pawn on %s\n", color_to_str(c),
    //           sq_str);
    // }

    square_t current_monarch = (c == WHITE) ? white_monarch : black_monarch;
    square_t opposite_monarch = (c == WHITE) ? black_monarch : white_monarch;


    // Pawn Distance to MONarch heuristic: sum of harmonic distance of
    // player's pieces to their monarch
    float prox_bonus_current_monarch = h_dist_matrix[sq.val][current_monarch.val];
    update_float(&score[c][PDMON], prox_bonus_current_monarch); 
    if (verbose) {
      printf("PDMON bonus %.2f for %s Pawn on %s\n", prox_bonus_current_monarch,
              color_to_str(c), sq_str);
    }

    // Pawn Distance to OPPonent heuristic: sum of harmonic distance of
    // player's pieces to opp monarch
    float prox_bonus_opposite_monarch = h_dist_matrix[sq.val][opposite_monarch.val];
    update_float(&score[c][PDOPP], prox_bonus_opposite_monarch);
    if (verbose) {
      printf("PDMON bonus %.2f for %s Pawn on %s\n", prox_bonus_opposite_monarch,
              color_to_str(c), sq_str);
    }

    // PMID heuristic: Pawns should try to be close to the center of
    // the board to maximize usefulness
    // int centrality = get_centrality(fil, rnk);
    // update_float(&score[c][PMID], centrality);
    // if (verbose) {
    //   printf("PMID bonus %d for %s Pawn on %s\n", centrality,
    //           color_to_str(c), sq_str);
    // }

    // PBLOCK heuristic: number of potential jumps that are blocked by the
    // pawn touch rule
    int blocked_squares = 0;
    cardinal_dir_t cardinals[] = {
        cardinal_of_file_dir(NORTH), cardinal_of_file_dir(SOUTH),
        cardinal_of_rank_dir(EAST), cardinal_of_rank_dir(WEST)}; // BATMAN NOTE: Make this a static const or something
    for (int jump_dir = 0; jump_dir < (int)COUNT_OF(cardinals); // BATMAN NOTE: Pat is making a faster way of checking this to see if a pawn can jump. Consult him.
          jump_dir++) {
      square_t dest = take_cardinal_step(sq, cardinals[jump_dir]);
      for (int adjacent_dir = 0; adjacent_dir < (int)COUNT_OF(cardinals);
            adjacent_dir++) {
        square_t adjacent =
            take_cardinal_step(dest, cardinals[adjacent_dir]);
        if (!square_eq(adjacent, sq) && is_pawn(&p->board, adjacent) && is_color(adjacent, c)) {
          blocked_squares++;
          break;
        }
      }
    }

    update_int(&score[c][PBLOCK], blocked_squares);

    // PISO heuristic: number of pawns that are not protected in any way
    // by another pawn
    if (blocked_squares == 0) {
      update_int(&score[c][PISO], -1);
    }

    // // PBOX heuristic: number of pawns in bounding box containing both
    // // monarchs

    // coord_t sq_rnk = rnk;
    // coord_t sq_fil = fil;
    // coord_t current_monarch_rnk = (c == WHITE) ? white_rnk : black_rnk;
    // coord_t current_monarch_fil = (c == WHITE) ? white_fil : black_fil;
    // coord_t opposite_monarch_rnk = (c == WHITE) ? black_rnk : white_rnk;
    // coord_t opposite_monarch_fil = (c == WHITE) ? black_fil : white_fil;
    // if ((sq_rnk <= current_monarch_rnk ||
    //       sq_rnk <= opposite_monarch_rnk) &&
    //     (sq_rnk >= current_monarch_rnk ||
    //       sq_rnk >= opposite_monarch_rnk) &&
    //     (sq_fil <= current_monarch_fil ||
    //       sq_fil <= opposite_monarch_fil) &&
    //     (sq_fil >= current_monarch_fil ||
    //       sq_fil >= opposite_monarch_fil)) { // BATMAN NOTE: Can this be computed more efficiently?? Theres got to be some sort of bit mask we can do to count pieces in the range
    //   update_int(&score[c][PBOX], 1);
    // }

    // Remove lsb
    current_pawns ^= next_pawn;
  }

  // LASER_COVERAGE heuristic
  // update_float(&score[WHITE][LCOVERAGE], laser_coverage(p, WHITE));
  // update_float(&score[BLACK][LCOVERAGE], laser_coverage(p, BLACK));

  int weights[NUM_HEURISTICS] = {PMAT_weight,  PDOPP_weight, PDMON_weight,
                                 MFACE_weight, MCEDE_weight, LCOVERAGE_weight,
                                 PMID_weight,  MMID_weight,  PBLOCK_weight,
                                 PISO_weight,  PBOX_weight};
  ev_score_t total_score[2] = {0};
  for (color_t c = 0; c <= 1; c++) {
    for (int i = 0; i < NUM_HEURISTICS; i++) {
      ev_score_t bonus = apply_weight(score[c][i], weights[i]);
      if (verbose) {
        printf("Total %s score of %d for %s\n", heuristic_strs[i],
               get(score[c][i]), color_to_str(c));
      }
      update_ev_score(&total_score[c], bonus);
      if (verbose) {
        printf("Final %s contribution of %d for %s\n", heuristic_strs[i],
               get(bonus), color_to_str(c));
      }
    }
  }

  int32_t tot = get(total_score[WHITE]) - get(total_score[BLACK]);

  if (RANDOMIZE) {
    int z = rand_r(&seed) % (RANDOMIZE * 2 + 1);
    int randomness = z - RANDOMIZE;
    tot = tot + randomness;
    if (verbose) {
      printf("Randomness of %d added\n",
             randomness * (1 - 2 * color_to_move_of(p)));
    }
  }

  if (color_to_move_of(p) == BLACK) {
    tot = -tot;
  }

  score_t final_score = tot / EV_SCORE_RATIO;

  // FOR TESTING ONLY!
  tbassert(final_score == old_eval(p, false), "Should be equal\n");

  return final_score;
}
