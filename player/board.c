#include "board.h"

#include "step_laser_table.h"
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

// Checks if there is a pawn at the given square
__attribute__((always_inline)) bool is_pawn(const board_t* board, square_t sq){
  return (sq.is_invalid) ? false : board->pieces & PIECE_MASK(sq);
}

// Checks if the given square is black or white (board is irrelevant lmao)
__attribute__((always_inline)) bool is_color(square_t sq, color_t c){
  // Have to compare to white to convert to bool
  return ((c ? BLACK_MASK : WHITE_MASK) & PIECE_MASK(sq));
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
                                                         const square_t sq) {
  return (piece_t){
      .typ = PAWN,
      .color =
          (BLACK_MASK >> OFFSET(sq)) & 1,  // Check if I can always pass this in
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

piece_t get_piece_at(const board_t* board, const square_t sq) {
  if (square_eq(sq, INVALID_SQUARE)) {
    return (piece_t){.typ = INVALID};
  }

  // Check if the piece is a pawn
  if (is_pawn(board, sq)){
    return get_pawn_piece_at(board, sq);
  }

  // check if piece is monarch.
  square_t white_monarch = get_monarch(board, WHITE);
  square_t black_monarch = get_monarch(board, BLACK);

  // instead of doing get_monarch_state, we can just verify
  // that the square is not invalid_square, since that would be returned by the
  // get_monarch function
  if (!square_eq(sq, INVALID_SQUARE) &&
      (square_eq(white_monarch, sq) || square_eq(black_monarch, sq))) {
    return get_monarch_piece_at(
        board, square_eq(white_monarch, sq) ? WHITE : BLACK, sq);
  }

  // else the piece is empty
  return (piece_t){.color = 0, .typ = EMPTY};

  // ignore case when piece in INVALID since we do not use padding / sentinels
}

void set_piece_at(board_t* board, square_t sq, piece_t piece) {
  square_t white_monarch, black_monarch;
  bool is_monarch = false;
  if (is_pawn(board, sq)) {
    board->zob_key =
        toggle_piece(board->zob_key, sq, get_pawn_piece_at(board, sq));
  } else if (square_eq(white_monarch = get_monarch(board, WHITE), sq) ||
             square_eq(black_monarch = get_monarch(board, BLACK), sq)) {
    is_monarch = true;
    board->zob_key = toggle_piece(
        board->zob_key, sq,
        get_monarch_piece_at(board,
                             square_eq(white_monarch, sq) ? WHITE : BLACK, sq));
  } else {
    board->zob_key = toggle_piece(board->zob_key, sq, (piece_t){.typ = EMPTY});
  }

  board->zob_key = toggle_piece(board->zob_key, sq, piece);

  uint64_t mask = PIECE_MASK(sq);
  uint64_t transpose_mask = PIECE_MASK(square_transpose(sq));
  if (piece.typ == PAWN) {
    board->pieces |= mask;
    board->pieces_transpose |= transpose_mask;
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
    board->pieces_transpose &= ~transpose_mask;

    // TODO: check if monarchs need to be emptied here, or if a different function can be 
    // responsible for monarch invalidation
    if (is_monarch) {
      // printf("invalidating monarch\n");
      board->monarchs[square_eq(white_monarch, sq) ? WHITE : BLACK] =
          0;  // lose rest of monarch bits because the piece becomes invalid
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

__attribute__((always_inline)) void check_board_zob(const board_t* board) {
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

uint64_t transpose_board(const uint64_t bitboard) {
  uint64_t b = bitboard;
  uint64_t k1 = 0xaa00aa00aa00aa00;
  uint64_t k2 = 0xcccc0000cccc0000;
  uint64_t k4 = 0xf0f0f0f00f0f0f0f;
  uint64_t t;
  t = b ^ (b << 36);
  b ^= k4 & (t ^ (b >> 36));
  t = k2 & (b ^ (b << 18));
  b ^= t ^ (t >> 18);
  t = k1 & (b ^ (b << 9));
  b ^= t ^ (t >> 9);
  return b;
}

laser_t get_laser_origin(const board_t* board, color_t c) {
  square_t sq = get_monarch(board, c);
  piece_t piece = get_monarch_piece_at(board, c, sq);

  if (piece.typ == EMPTY || piece.typ == INVALID) {
    return (laser_t){.sq = INVALID_SQUARE};
  }

  tbassert(piece.typ == MONARCH, "ptype: %d\n", piece.typ);
  return (laser_t){.sq = sq, .beam_dir = piece.monarch_ori, .is_hit = false};
}

__attribute__((always_inline)) void step_laser(const board_t* board, laser_t* laser) {
  if (laser->is_hit || square_eq(laser->sq, INVALID_SQUARE)) return;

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

__attribute__((always_inline)) void multi_step_laser(const board_t* board, laser_t* laser) {
    if (laser->is_hit || square_eq(laser->sq, INVALID_SQUARE)) return;
    #ifdef DEBUG
      // Compute sanity checks
      square_t og = laser->sq;
      uint64_t t_board = transpose_board(board->pieces);
    #endif

    tbassert(board->pieces_transpose == t_board, "Board transpose is inaccurate. Curr: [%lx] Correct: [%lx]\n", board->pieces_transpose, t_board);
    
    // Adding in monarchs so they can be hit
    uint64_t pieces_and_monarchs = board->pieces;
    uint8_t white_monarch_pos = board->monarchs[WHITE] & MONARCH_POSITION_MASK;
    uint8_t black_monarch_pos = board->monarchs[BLACK] & MONARCH_POSITION_MASK;

    // Transpose the board/monarch positions if vertical
    if (laser->beam_dir.is_file_dir){
      pieces_and_monarchs = board->pieces_transpose;
      white_monarch_pos = val_transpose(white_monarch_pos);
      black_monarch_pos = val_transpose(black_monarch_pos); 
    }

    // Add in monarchs
    if (get_monarch_state(board, WHITE) == ALIVE){
      pieces_and_monarchs |= 1ULL << (63 - white_monarch_pos);
    }
    if (get_monarch_state(board, BLACK) == ALIVE){
      pieces_and_monarchs |= 1ULL << (63 - black_monarch_pos);
    }

    #ifdef DEBUG
      if (laser->beam_dir.is_file_dir){
        // Sanity check that the monarchs were correctly placed in the board
        uint64_t non_transposed_full_board = (board->pieces);
        if (get_monarch_state(board, WHITE) == ALIVE){
          non_transposed_full_board |=
              1ULL << (63 - (board->monarchs[WHITE] & MONARCH_POSITION_MASK));
        }
        if (get_monarch_state(board, BLACK) == ALIVE){
          non_transposed_full_board |=
              1ULL << (63 - (board->monarchs[BLACK] & MONARCH_POSITION_MASK));
        }
        uint64_t transposed_monarchs =
            transpose_board(non_transposed_full_board);

        tbassert(pieces_and_monarchs == transposed_monarchs, 
        "Monarchs incorrectly added to transposed board. Got [%16lx], expected [%16lx]", 
        pieces_and_monarchs, transposed_monarchs);
      }
    #endif

    // Interpret as a laser firing down a row. laser_start is the index in the row that the laser is firing from
    // row_ind is the index of the entire row
    uint8_t laser_start = laser->beam_dir.is_file_dir ? rnk_of(laser->sq) : fil_of(laser->sq);
    uint8_t row_ind = laser->beam_dir.is_file_dir ? fil_of(laser->sq) : rnk_of(laser->sq);

    // Get the row of the laser
    uint8_t row = ((uint8_t*)&pieces_and_monarchs)[row_ind];

    // Computed both directions - N/E | S/W
    uint8_t hit_idx = STEP_LASER_TABLE[row][laser_start];
    
    // Select between first bits and last bits of hit_idx
    hit_idx = laser->beam_dir.file_dir.is_north ? hit_idx >> 4 : hit_idx & 15;

    // If top bit is 1 then it's invalid
    if (hit_idx > 7){ 
      laser->sq = INVALID_SQUARE;
      return;
    }

    // wondering if there is a parity bithack to exploit here. hit_idx^row_ind?
    laser->sq = laser->beam_dir.is_file_dir ? square_of(row_ind, hit_idx) : square_of(hit_idx, row_ind);
    
    piece_t piece = get_piece_at(board, laser->sq);
    
    switch (piece.typ) {
    case EMPTY:
      tbassert(false, "Selected an Empty square at (%d, %d). Laser Origin at (%d, %d) firing fil? %d is north? %d\n", rnk_of(laser->sq), fil_of(laser->sq), rnk_of(og), fil_of(og), laser->beam_dir.is_file_dir, laser->beam_dir.file_dir.is_north);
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
      tbassert(false, "Multistep should never set invalid here");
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
