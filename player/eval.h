// Copyright (c) 2022 MIT License by 6.172 / 6.106 Staff

#ifndef EVAL_H
#define EVAL_H

#include <stdbool.h>

#include "move_gen.h"
#include "search.h"

#define EV_SCORE_RATIO 100  // Ratio of ev_score_t values to score_t values

// ev_score_t values
#define PAWN_EV_VALUE (PAWN_VALUE * EV_SCORE_RATIO)

// shorter version of PAWN_EV_VALUE to fit in table
#define P_EV_VAL PAWN_EV_VALUE

#define WEIGHT_SCALE (1 << 20)

score_t eval(position_t* p, bool verbose);

static const float FAST_DISTANCE[8][8] = {{0.        , 0.5       , 0.66666667, 0.75      , 0.8       ,0.83333333, 0.85714286, 0.875     },
                                          {0.5       , 0.5       , 0.5       , 0.5       , 0.5       ,0.5       , 0.5       , 0.5       },
                                          {0.66666667, 0.5       , 0.44444444, 0.41666667, 0.4       ,0.38888889, 0.38095238, 0.375     },
                                          {0.75      , 0.5       , 0.41666667, 0.375     , 0.35      ,0.33333333, 0.32142857, 0.3125    },
                                          {0.8       , 0.5       , 0.4       , 0.35      , 0.32      ,0.3       , 0.28571429, 0.275     },
                                          {0.83333333, 0.5       , 0.38888889, 0.33333333, 0.3       ,0.27777778, 0.26190476, 0.25      },
                                          {0.85714286, 0.5       , 0.38095238, 0.32142857, 0.28571429,0.26190476, 0.24489796, 0.23214286},
                                          {0.875     , 0.5       , 0.375     , 0.3125    , 0.275     ,0.25      , 0.23214286, 0.21875   }};

#endif  // EVAL_H
