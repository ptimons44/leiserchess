#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"

#include <stdio.h>
#include <stdlib.h>
#include <csi/csi.h>

// This tool reports the number of times each function in the program
// was executed.

// TODO: Add global variables for tracking function coverage.
long *funcs_executed = NULL;
csi_id_t num_funcs = 0;

// TODO: Add a report function.
void report() {
  printf("CSI-cov report:\n");
  for (csi_id_t i = 0; i < num_funcs; i++) {
    const source_loc_t *source_loc = __csi_get_func_source_loc(i);
    printf("function %s executed %lu times\n", 
      source_loc->name, 
      funcs_executed[i]);
  }
  
  free(funcs_executed);
}

void __csi_init() {
  // TODO: Register the report function to run at exit.
  atexit(report);
}

void __csi_unit_init(const char* const file_name,
                     const instrumentation_counts_t counts) {
  // Expand any data structures to accommodate the additional functions
  // in this compilation unit.
  funcs_executed = (long*) realloc(funcs_executed, (num_funcs + counts.num_func) *sizeof(long));

  // TODO: Fill this in.
  for(int i = 0; i < counts.num_func; i++) {
    funcs_executed[num_funcs+i] = 0;
  }
  num_funcs += counts.num_func;
}

// TODO: Fill in the appropriate hooks (see API reference at the end
// of the handout).
void __csi_func_entry(const csi_id_t func_id, const func_prop_t prop) {
  funcs_executed[func_id]++;
}

#pragma GCC diagnostic pop