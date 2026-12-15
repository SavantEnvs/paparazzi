/*
 * Fuzz sw/logalizer/sd2log.c, the tool that converts an SD-card telemetry log
 * (PPRZLOG frames written by the airborne logger) into .log/.data files.
 * The input is the SD log file; it goes through the tool's own entry, convert_file()
 * (what main() calls for `sd2log <log> <outdir> --tlm`), against the pprzlink
 * message definitions in $PAPARAZZI_HOME/var/messages.xml.
 */
#define main sd2log_main
#include "../../sw/logalizer/sd2log.c"
#undef main

#ifndef PPRZ_HOME_DEFAULT
#define PPRZ_HOME_DEFAULT "/opt/toolchains/deps/pprzlink-eb8c6f0/home"
#endif

static char out_dir[PATH_MAX];
static char in_file[PATH_MAX];

/* Remove every file convert_file() wrote, so each input starts from an empty outdir. */
static void clean_out_dir(void)
{
  DIR *d = opendir(out_dir);
  if (!d) {
    return;
  }
  struct dirent *e;
  char p[PATH_MAX];
  while ((e = readdir(d)) != NULL) {
    if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
      continue;
    }
    snprintf(p, sizeof(p), "%s/%s", out_dir, e->d_name);
    unlink(p);
  }
  closedir(d);
}

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  (void)argc;
  (void)argv;
  if (!getenv("PAPARAZZI_HOME")) {
    setenv("PAPARAZZI_HOME", PPRZ_HOME_DEFAULT, 1);
  }
  const char *tmp = getenv("TMPDIR");
  if (!tmp || !tmp[0]) {
    tmp = "/tmp";
  }
  snprintf(out_dir, sizeof(out_dir), "%s/sd2log_fuzz_XXXXXX", tmp);
  if (!mkdtemp(out_dir)) {
    perror("mkdtemp");
    abort();
  }
  snprintf(in_file, sizeof(in_file), "%s.in", out_dir);
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  FILE *f = fopen(in_file, "wb");
  if (!f) {
    abort();
  }
  if (size && fwrite(data, 1, size, f) != size) {
    abort();
  }
  fclose(f);
  clean_out_dir();
  convert_file(in_file, out_dir, true);
  clean_out_dir();
  return 0;
}
