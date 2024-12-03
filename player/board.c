#include "board.h"

#include "tbassert.h"
#include "util.h"
#include "zob.h"

#define MONARCH_CARDINAL_DIR_INDEX(u, v) ((u << 1) | v)

board_t init_board() {
  // printf("started init\n");
  board_t result = (board_t){.color_to_move = WHITE, .zob_key = 0, .monarchs = {0x00, 0x00}};

  for (coord_t fil = 0; fil < BOARD_WIDTH; fil++) {
    for (coord_t rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      square_t sq = square_of(fil, rnk);
      result.zob_key = toggle_piece(result.zob_key, sq, (piece_t){.typ = EMPTY});
    }
  }
  // printf("finidhed init\n");
  return result;
}

monarch_direction_t get_monarch_direction(const board_t* board, color_t c) {
  square_t sq = get_monarch(board, c);
  int u = (board->u>>OFFSET(sq))&1;
  int v = (board->v>>OFFSET(sq))&1;
  if (u & v) {
    return EAST_M;
  }
  else if (u) {
    return SOUTH_M;
  }
  else if (v) {
    return NORTH_M;
  }
  else {
    tbassert((u==0) && (v==0), "u: %d, v: %d\n", u, v);
    return WEST_M;
  }
}

// Returns 1 if alive and 0 if dead
__attribute__((always_inline)) monarch_state_t
get_monarch_state(const board_t* board, color_t c) {
  return ((board->monarchs[c] & MONARCH_IS_ALIVE_MASK)) ? ALIVE : DEAD;
}


// TODO: If monarch is removed from the game, it must be set to INVALID_SQUARE
__attribute__((always_inline)) square_t get_monarch(const board_t* board,
                                                    color_t c) {
  return (get_monarch_state(board, c) == ALIVE)
             ? (square_t){.val = board->monarchs[c] & MONARCH_POSITION_MASK,
                          .is_invalid = 0}
             : INVALID_SQUARE;
}

// Gets the pawn piece at a square. Assumes that there is a pawn at the square
__attribute__((always_inline)) piece_t get_pawn_piece_at(const board_t* board,
                                                         square_t sq) {
  return (piece_t){
      .typ = PAWN,
      .color = (BLACK_MASK >> OFFSET(sq)) & 1, // Check if I can always pass this in
      .pawn_ori = (ordinal_dir_t){
          .file_component = {.is_north = ((board->v >> OFFSET(sq)) & 1)},
          .rank_component = {.is_east = ((board->u >> OFFSET(sq)) & 1)}}};
}

// Gets the monarch piece at a square. Assumes that there is a live monarch at
// the square
__attribute__((always_inline)) piece_t
get_monarch_piece_at(const board_t* board, const color_t c, const square_t sq) {
  return (piece_t){
      .typ = MONARCH,
      .color = c,
      .monarch_ori = monarch_ori_table[MONARCH_CARDINAL_DIR_INDEX(
          ((board->u >> OFFSET(sq)) & 1), ((board->v >> OFFSET(sq)) & 1))]};
}

piece_t get_piece_at(const board_t* board, square_t sq) {

  if (square_eq(sq, INVALID_SQUARE)) {
    return (piece_t){.typ = INVALID};
  }

  // printf("get piece at %d\n", square_to_index(sq));
  // return board->pieces[square_to_index(sq)];
  piece_t piece;

  // Check if the piece is a pawn
  if (board->pieces & PIECE_MASK(sq)) {
    // piece is pawn
    piece.typ = PAWN;
    piece.color = (BLACK_MASK>>OFFSET(sq)) & 1;
    piece.pawn_ori = (ordinal_dir_t){
      .file_component = {.is_north = (board->v>>OFFSET(sq))&1}, 
      .rank_component = {.is_east = ((board->u>>OFFSET(sq))&1)}
      };
    return piece;
  }

  // check if piece is monarch. 
  square_t white_monarch = get_monarch(board, WHITE);
  square_t black_monarch = get_monarch(board, BLACK);
  // printf("white monarch: %d, black monarch: %d\n", white_monarch.val, black_monarch.val);
  // instead of doing get_monarch_state, we can just verify that the square is not invalid_square, since 
  // that would be returned by the get_monarch function
  if (!square_eq(sq, INVALID_SQUARE) && 
    (square_eq(white_monarch, sq) || square_eq(black_monarch, sq))) {
    
    piece.typ = MONARCH;
    piece.color = square_eq(white_monarch, sq) ? WHITE : BLACK;
    int u = (board->u>>OFFSET(sq))&1;
    int v = (board->v>>OFFSET(sq))&1;
    cardinal_dir_t monarch_ori;
    if (u & v) {
      monarch_ori = (cardinal_dir_t){.is_file_dir= false, .rank_dir = EAST};
    }
    else if (u) {
      monarch_ori = (cardinal_dir_t){.is_file_dir = true, .file_dir = SOUTH};
    }
    else if (v) {
      monarch_ori = (cardinal_dir_t){.is_file_dir = true, .file_dir = NORTH};
    }
    else {
      tbassert((u==0) && (v==0), "u: %d, v: %d\n", u, v);
      monarch_ori = (cardinal_dir_t){.is_file_dir= false, .rank_dir = WEST};
    }
    piece.monarch_ori = monarch_ori;
    return piece;
  }
  
  // else the piece is empty
  piece.typ = EMPTY;
  piece.color = 0;
  return piece;

  // ignore case when piece in INVALID since we do not use padding / sentinels
}

void set_piece_at(board_t* board, square_t sq, piece_t piece) {
  piece_t old_piece = get_piece_at(board, sq);
  board->zob_key = toggle_piece(
      toggle_piece(board->zob_key, sq, old_piece), sq, piece);

  uint64_t mask = PIECE_MASK(sq);
  if (piece.typ == PAWN) {
    board->pieces |= mask;
    board->v ^= ((mask & board->v) ^ (((uint64_t) piece.pawn_ori.file_component.is_north) << OFFSET(sq)));
    board->u ^= ((mask & board->u) ^ (((uint64_t) piece.pawn_ori.rank_component.is_east) << OFFSET(sq)));
  }
  else if (piece.typ == MONARCH) {
    board->monarchs[piece.color] = 0x40 | square_to_index(sq);
    uint64_t u, v;
    if (piece.monarch_ori.is_file_dir) {
      // N or S
      if (piece.monarch_ori.file_dir.is_north) {
        // N
        v = 1;
        u = 0;
      }
      else {
        // S
        v = 0;
        u = 1;
      }
    }
    else {
      // E or W
      if (piece.monarch_ori.rank_dir.is_east) {
        // E
        v = 1;
        u = 1;
      }
      else {
        // W
        v = 0;
        u = 0;
      }
    }
    board->v ^= ((mask & board->v) ^ (v << OFFSET(sq)));
    board->u ^= ((mask & board->u) ^ (u << OFFSET(sq)));
  }
  else {
    // EMPTY PIECE
    tbassert(piece.typ == EMPTY, "piece.typ: %d\n", piece.typ);
    
    // empty if piece is pawn
    uint64_t mask = ~PIECE_MASK(sq);
    board->pieces &= mask;

    // TODO: check if monarchs need to be emptied here, or if a different function can be 
    // responsible for monarch invalidation
    if (old_piece.typ == MONARCH) {
      // printf("invalidating monarch\n");
      board->monarchs[old_piece.color] = 0; // lose rest of monarch bits because the piece becomes invalid
    }

  }
  // printf("finished set piece at %d\n", square_to_index(sq));
}

__attribute__((always_inline)) void toggle_color_to_move(board_t* board) {
  board->color_to_move = opp_color(board->color_to_move);
  board->zob_key = swap_color_to_move(board->zob_key);
}

uint64_t recompute_zob(const board_t* board) {
  uint64_t recomputed_key = 0;
  for (coord_t fil = 0; fil < BOARD_WIDTH; fil++) {
    for (coord_t rnk = 0; rnk < BOARD_WIDTH; rnk++) {
      square_t sq = square_of(fil, rnk);
      // square_t sq = (square_t){.val = fil * BOARD_WIDTH + rnk};
      recomputed_key =
          toggle_piece(recomputed_key, sq, get_piece_at(board, sq));
    }
  }
  if (board->color_to_move == BLACK) {
    recomputed_key = swap_color_to_move(recomputed_key);
  }
  return recomputed_key;
}

void check_board_zob(const board_t* board) {
  tbassert(board->zob_key == recompute_zob(board),
           "board->zob_key: %" PRIu64 ", zob-key: %" PRIu64 "\n",
           board->zob_key, recompute_zob(board));
  MARK_USED(board);
}

__attribute__((always_inline)) void rotate_piece(piece_t* p, rot_t rot) {
  if (p->typ == PAWN) {
    p->pawn_ori = rotate_ordinal(p->pawn_ori, rot);
  } else {
    p->monarch_ori = rotate_cardinal(p->monarch_ori, rot);
  }
}

laser_t get_laser_origin(const board_t* board, color_t c) {
  square_t sq = get_monarch(board, c);
  piece_t piece = get_monarch_piece_at(board, c, sq);

  // Assume that the monarch is alive
  // if (piece.typ == EMPTY || piece.typ == INVALID) {
  //   return (laser_t){.sq = INVALID_SQUARE};
  // }

  tbassert(piece.typ == MONARCH, "ptype: %d\n", piece.typ);
  return (laser_t){.sq = sq, .beam_dir = piece.monarch_ori, .is_hit = false};
}

void step_laser(const board_t* board, laser_t* laser) {
  if (laser->is_hit || square_eq(laser->sq, INVALID_SQUARE)) return;
  
  // check that the laser is still on the board
  if (laser->beam_dir.is_file_dir) {
    // N or S
    if (laser->beam_dir.file_dir.is_north && (rnk_of(laser->sq) == 7)) {
      laser->sq = INVALID_SQUARE;
      return;
    }
    if (!laser->beam_dir.file_dir.is_north && (rnk_of(laser->sq) == 0)) {
      laser->sq = INVALID_SQUARE;
      return;
    }
  }
  else {
    // E or W
    if (laser->beam_dir.rank_dir.is_east && (fil_of(laser->sq) == 7)) {
      laser->sq = INVALID_SQUARE;
      return;
    }
    if (!laser->beam_dir.rank_dir.is_east && (fil_of(laser->sq) == 0)) {
      laser->sq = INVALID_SQUARE;
      return;
    }
  }

  laser->sq = take_cardinal_step(laser->sq, laser->beam_dir);
  piece_t piece = get_piece_at(board, laser->sq);
  switch (piece.typ) {
    case EMPTY:
      break;
    case PAWN: {
      cardinal_dir_t inverted_beam = rotate_cardinal(laser->beam_dir, UTURN);
      cardinal_dir_t mirror_rank_dir =
          cardinal_of_rank_dir(piece.pawn_ori.rank_component);
      cardinal_dir_t mirror_file_dir =
          cardinal_of_file_dir(piece.pawn_ori.file_component);
      if (cardinal_dir_eq(inverted_beam, mirror_rank_dir)) {
        laser->beam_dir = mirror_file_dir;
      } else if (cardinal_dir_eq(inverted_beam, mirror_file_dir)) {
        laser->beam_dir = mirror_rank_dir;
      } else {
        laser->is_hit = true;
      }
      break;
    }
    case MONARCH:
      laser->is_hit = true;
      break;
    case INVALID:  // Ran off edge of board
      laser->sq = INVALID_SQUARE;
      break;
    default:  // Shouldn't happen, man!
      tbassert(false, "Like porkchops and whipped cream.\n");
      break;
  }
}

static const char* color_strs[3] = {"White", "Black"};
__attribute__((always_inline)) const char* color_to_str(color_t c) {
  return color_strs[c];
}

__attribute__((always_inline)) color_t opp_color(color_t c) {
  return (c == WHITE) ? BLACK : WHITE;
}
