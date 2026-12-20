#ifndef KP_PLAYBACK_QUEUE_H
#define KP_PLAYBACK_QUEUE_H

/* Owns local track paths, traversal and shuffle history. */
static int queue_count = 0, queue_index = 0;
static bool shuffle_seen[MAX_FILES];
static int shuffle_seen_count;
static char *queue_paths[MAX_FILES];

static void clear_queue(void) {
  for (int i = 0; i < queue_count; i++)
    free(queue_paths[i]);
  queue_count = 0;
  queue_index = 0;
  memset(shuffle_seen, 0, sizeof(shuffle_seen));
  shuffle_seen_count = 0;
}
static void build_queue(void) {
  clear_queue();
  bool music = audio_file(items[selected].name);
  for (int i = 0; i < total; i++) {
    if (items[i].dir || audio_file(items[i].name) != music)
      continue;
    const char *p = items[i].path;
    if (!p)
      continue;
    if (i == selected)
      queue_index = queue_count;
    queue_paths[queue_count] = strdup(p);
    if (queue_paths[queue_count])
      queue_count++;
  }
}
static bool queue_advance(int direction, bool natural) {
  if (queue_count <= 0 || queue_index < 0 || queue_index >= queue_count) return false;
  if (natural && repeat_mode == 1) return true;
  if (shuffle_enabled && playing_audio && direction > 0) {
    if (!shuffle_seen[queue_index]) {
      shuffle_seen[queue_index] = true;
      shuffle_seen_count++;
    }
    int left = queue_count - shuffle_seen_count;
    if (!left) {
      if (repeat_mode != 2) return false;
      memset(shuffle_seen, 0, sizeof(shuffle_seen));
      shuffle_seen_count = 0;
      if (queue_count > 1) { shuffle_seen[queue_index] = true; shuffle_seen_count = 1; }
      left = queue_count - shuffle_seen_count;
    }
    int chosen = rand() % left;
    for (int i = 0; i < queue_count; i++) {
      if (!shuffle_seen[i] && chosen-- == 0) { queue_index = i; return true; }
    }
    return false;
  }
  int next = queue_index + direction;
  if (next < 0 || next >= queue_count) {
    if (repeat_mode != 2) return false;
    next = next < 0 ? queue_count - 1 : 0;
  }
  queue_index = next;
  return true;
}
static void next_media(int direction) {
  if (queue_advance(direction, false)) play_path(queue_paths[queue_index]);
}

#endif /* KP_PLAYBACK_QUEUE_H */
