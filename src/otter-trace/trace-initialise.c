#include "public/feature-macros.h"
#include "public/otter-trace/trace-initialise.h"
#include "trace-archive-impl.h"
#include "trace-archive.h"
#include "public/debug.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <inttypes.h>
#include "trace-state.h"
#include "trace-static-constants.h"
#include "trace-unique-refs.h"
#include "trace-region.h"

enum { char_buff_sz = 1024 };

static void write_str_ref_cbk(const char *s, OTF2_StringRef ref,
                              void *def_writer);

/**
 * @brief Copy the process' memory map from /proc/self/maps to aux/maps within
 * the trace directory. This information can be used to match return addresses
 * to source locations.
 *
 * @param opt The runtime options passed to Otter.
 */
static void trace_copy_proc_maps(const char *, const char *);

trace_state_t *trace_initialise(otter_opt_t *opt) {
  // Determine the archive name from the options
  char archive_name[default_name_buf_sz + 1] = {0};
  char *p = &archive_name[0];

  /* Copy filename */
  strncpy(p, opt->tracename, default_name_buf_sz - strlen(archive_name));
  p = &archive_name[0] + strlen(archive_name);

  /* Copy hostname */
  if (opt->append_hostname) {
    strncpy(p, ".", default_name_buf_sz - strlen(archive_name));
    p = &archive_name[0] + strlen(archive_name);
    strncpy(p, opt->hostname, default_name_buf_sz - strlen(archive_name));
    p = &archive_name[0] + strlen(archive_name);
  }

  /* Copy PID */
  strncpy(p, ".", default_name_buf_sz - strlen(archive_name));
  p = &archive_name[0] + strlen(archive_name);
  snprintf(p, default_name_buf_sz - strlen(archive_name), "%u", getpid());
  p = &archive_name[0] + strlen(archive_name);

  /* Copy path + filename */
  char archive_path[default_name_buf_sz + 1] = {0};
  snprintf(archive_path, default_name_buf_sz, "%s/%s", opt->tracepath,
           archive_name);

  fprintf(stderr, "%-30s %s/%s\n", "Trace output path:", opt->tracepath,
          archive_name);

  trace_state_t *state = calloc(1, sizeof(*state));
  if (state == NULL) {
    LOG_ERROR("Failed to allocate trace_state_t");
    return NULL;
  }

  state->archive_name = strdup(archive_name);
  /* Store archive name in options struct */
  opt->archive_name = state->archive_name;

  pthread_mutex_init(&state->global_def_writer.lock, NULL);
  pthread_mutex_init(&state->strings.lock, NULL);

  bool archive_initialised = trace_initialise_archive(
      state, &archive_path[0], archive_name, opt->event_model,
      &state->archive.instance, &state->global_def_writer.instance);

  if (!archive_initialised) {
    LOG_ERROR("Failed to initialise archive");
    pthread_mutex_destroy(&state->global_def_writer.lock);
    pthread_mutex_destroy(&state->strings.lock);
    free(state->archive_name);
    opt->archive_name = NULL;
    free(state);
    return NULL;
  }

  state->strings.instance =
      string_registry_make(get_unique_str_ref_void, state);

  trace_copy_proc_maps(opt->tracepath, archive_name);

  return state;
}

static void trace_copy_proc_maps(const char *tracepath, const char *archive_name) {
  char oname[char_buff_sz] = {0};
  FILE *ifile = NULL;
  FILE *ofile = NULL;
  char *linebuff = NULL;
  size_t linesize = 0;

  // create aux files dir
  snprintf(oname, char_buff_sz, "%s/%s/aux", tracepath, archive_name);
  if (mkdir(oname, 0755) == -1) {
    LOG_ERROR("(line %d) Error while making dir %s: %s", __LINE__, oname,
              strerror(errno));
    goto exit_error;
  } else {
    LOG_DEBUG("created dir: %s", oname);
  }

  // open maps file
  if ((ifile = fopen("/proc/self/maps", "r")) == NULL) {
    LOG_ERROR("(line %d) Error opening file /proc/self/maps: %s", __LINE__,
              strerror(errno));
    goto exit_error;
  }

  // open output
  snprintf(oname, char_buff_sz, "%s/%s/aux/maps", tracepath,
           archive_name);
  if ((ofile = fopen(oname, "w")) == NULL) {
    LOG_ERROR("(line %d) Error opening file %s: %s", __LINE__, oname,
              strerror(errno));
    goto exit_error;
  }

  // copy ifile -> ofile
  while (getline(&linebuff, &linesize, ifile) > 0) {
    size_t linelen = strlen(linebuff);
    linebuff[linelen - 1] =
        '\0'; // replace delimiting newline with null-byte for logging
    LOG_DEBUG("/proc/self/maps: %s", linebuff);
    if (fprintf(ofile, "%s\n", linebuff) < 0) {
      LOG_ERROR("(line %d) Error writing to file %s: %s", __LINE__, oname,
                strerror(errno));
      goto exit_error;
    }
  }

  LOG_DEBUG("copied memory map to %s", oname);

exit_error:
  if (ifile)
    fclose(ifile);
  if (ofile)
    fclose(ofile);
  if (linebuff)
    free(linebuff);
  return;
}

bool trace_finalise(trace_state_t *state, const trace_region_def_t region_defs[], size_t num_regions) {
  bool result = true;
  if (state == NULL) {
    LOG_ERROR("trace_finalise called with NULL state");
    return false;
  }
  LOG_DEBUG("=== Finalising trace ===");
  // Must write string definitions before region definitions so that region definitions can refer
  // to their internal strings
  LOG_DEBUG(" :: write string definitions");
  string_registry_apply(state->strings.instance, write_str_ref_cbk,
                        state->global_def_writer.instance);
  string_registry_delete(state->strings.instance);
  LOG_DEBUG(" :: write %zu region definitions", num_regions);
  for (size_t i = 0; i < num_regions; ++i) {
      LOG_DEBUG("write region definition %zu/%zu", i+1, num_regions);
      if (!(result = trace_write_region_definition(state, &region_defs[i]))) {
          LOG_ERROR("failed to write region definition %" PRIu32, region_defs[i].ref);
      }
  }
  result = trace_finalise_archive(state, state->archive.instance);
  pthread_mutex_destroy(&state->global_def_writer.lock);
  pthread_mutex_destroy(&state->strings.lock);
  if (state->archive_name) {
    free(state->archive_name);
    state->archive_name = NULL;
  }
  free(state);
  return result;
}

static void write_str_ref_cbk(const char *s, OTF2_StringRef ref,
                              void *def_writer) {
  trace_archive_write_string_ref((OTF2_GlobalDefWriter *)def_writer, ref, s);
}
