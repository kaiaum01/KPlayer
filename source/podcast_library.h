#ifndef KP_PODCAST_LIBRARY_H
#define KP_PODCAST_LIBRARY_H

/* Episode IDs are shared by the feed and its offline copy. */
static bool podcast_id_valid(const char *id) {
  return strlen(id) == 24 && strspn(id, "0123456789abcdef") == 24;
}

static bool podcast_commit(FILE *out, const char *tmp, const char *path) {
  bool ok = !ferror(out);
  if (fclose(out) == 0 && ok && rename(tmp, path) == 0) return true;
  remove(tmp);
  return false;
}

/* -1 means finished, zero means new. One small file per played episode. */
static long long podcast_position(const char *id) {
  if (!podcast_id_valid(id)) return 0;
  char path[96];
  snprintf(path, sizeof(path), PODCAST_DATA "pos-%s", id);
  FILE *f = fopen(path, "r");
  if (!f) return 0;
  long long ms;
  bool ok = fscanf(f, "%lld", &ms) == 1;
  fclose(f);
  return ok && ms >= -1 && ms <= 604800000LL ? ms : 0;
}

static bool podcast_store_position(const char *id, long long ms) {
  if (!podcast_id_valid(id) || ms < -1 || ms > 604800000LL) return false;
  char path[96];
  snprintf(path, sizeof(path), PODCAST_DATA "pos-%s", id);
  const char *tmp = PODCAST_DATA ".position.tmp";
  FILE *out = fopen(tmp, "w");
  if (!out) return false;
  fprintf(out, "%lld\n", ms);
  return podcast_commit(out, tmp, path);
}

/* Recent episodes are newest first. Listen later preserves insertion order. */
static int podcast_index_update(const PodcastRow *row, bool later) {
  if (!podcast_id_valid(row->id) || strpbrk(row->name, "\t\r\n") ||
      strpbrk(row->source, "\t\r\n")) return -1;
  const char *path = later ? PODCAST_DATA "later.tsv" : PODCAST_DATA "recent.tsv";
  const char *tmp = PODCAST_DATA ".library.tmp";
  FILE *in = fopen(path, "r");
  if (!in && errno != ENOENT) return -1;
  FILE *out = fopen(tmp, "w");
  if (!out) {
    if (in) fclose(in);
    return -1;
  }
  bool found = false, ok = true;
  int count = 0;
  if (!later) {
    fprintf(out, "%s\t%s\t%s\n", row->name, row->source, row->id);
    count++;
  }
  char line[4096];
  while (in && fgets(line, sizeof(line), in)) {
    char *id = strrchr(line, '\t');
    if (!id || !strchr(line, '\n')) continue;
    if (!strncmp(id + 1, row->id, 24) && (id[25] == '\n' || id[25] == '\r')) {
      found = true;
      continue;
    }
    if (count < PODCAST_LIMIT) {
      fputs(line, out);
      count++;
    }
  }
  if (in) {
    ok = !ferror(in);
    fclose(in);
  }
  if (later && !found) {
    if (count >= PODCAST_LIMIT) ok = false;
    else fprintf(out, "%s\t%s\t%s\n", row->name, row->source, row->id);
  }
  if (!ok) {
    fclose(out);
    remove(tmp);
    return -1;
  }
  if (!podcast_commit(out, tmp, path)) return -1;
  return later && found ? 0 : 1;
}
#endif
