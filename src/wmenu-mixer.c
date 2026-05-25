#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#define STR_MAX 512
#define PWCLI_CMD "pw-cli list-objects Node"
#define PWCLI_GETVOLUME "wpctl get-volume"
#define PWCLI_SETVOLUME "wpctl set-volume"
#define PWCLI_TOGGLEMUTE "wpctl set-mute"
#define INCR_DECR 5
#define WM_BG "#000000"       // normal background color
#define WM_FG "#DADADA"       // normal text color
#define WM_SBG "#006773"      // selection background
#define WM_SFG "#FBFBFB"      // selection text color
#define WM_PT "Volume Mixer:" // prompt to the left of the input field
#define WM_PBG "#000000"      // prompt background color
#define WM_PFG "#FBFBFB"      // prompt text color
enum volume { UP, DOWN };
typedef struct {
  uint32_t id;
  char volume[10];
  bool muted;
  char application_name[STR_MAX];
} wpstream_t;
typedef struct {
  wpstream_t *items;
  size_t count;
} wpstreamarray_t;

char *exec_cmd(const char *cmd) {
  FILE *pipe = popen(cmd, "r");
  if (!pipe) {
    perror("wmenu-mixer.popen: ");
    return NULL;
  }
  char *ret = calloc(STR_MAX, sizeof(char));
  if (!ret) {
    perror("wmenu-mixer.calloc: ");
    return NULL;
  }
  fgets(ret, STR_MAX, pipe);
  ret[strcspn(ret, "\n")] = '\0';
  pclose(pipe);
  return ret;
}
char *get_percent(char *src) {
  static char ret[10];
  if (!src) {
    *ret = '\0'; //Return empty string in case of non existant input
    return ret;
  }
  if (*src != '1')
    src++;
  size_t j = 0;
  for (size_t i = 0; i < 6 && src[i]; i++) {
    if (isdigit(src[i])) {
      ret[j] = src[i];
      j++;
    }
  }
  ret[j] = '%';
  ret[j + 1] = '\0';
  return ret;
}
wpstreamarray_t *wpgetstreams() {
  wpstreamarray_t *ret = malloc(sizeof(wpstreamarray_t));
  if (!ret) {
    perror("wmenu-mixer.malloc: ");
    goto err;
  }
  ret->count = 0;
  ret->items = malloc((ret->count + 1) * sizeof(wpstream_t));
  if (!ret) {
    perror("wmenu-mixer.realloc: ");
    goto err;
  }
  wpstream_t curr = {0};
  uint32_t curr_id;
  char *res;
  char *end_ptr;
  FILE *pipe = popen(PWCLI_CMD, "r");
  if (!pipe) {
    perror("wmenu-mixer.popen: ");
    goto err;
  }
  char line_buffer[STR_MAX];
  fgets(line_buffer, STR_MAX, pipe);
  while (!feof(pipe)) {
    if (line_buffer[1] != '\t') { //Entry titles have a single tab character, details have two.
      if (!strchr(line_buffer, ','))
        continue;
      res = line_buffer;
      while (res && !isdigit(*res))
        res++;
      curr_id = strtol(res, &end_ptr, 10);
      if (curr_id == 0 || *end_ptr != ',') //Incorrect read, stream id should end with a comma
        continue;
      curr.id = curr_id;
      while (fgets(line_buffer, STR_MAX, pipe) &&
             line_buffer[1] == '\t') { // Find Application Name
        if (!curr.application_name[0] &&
            strstr(line_buffer, "application.name")) {
          res = strchr(line_buffer, '\"') + 1;
          *strchr(res, '\"') = '\0';
          strcpy(curr.application_name, res);
        }
      }
      if (curr.application_name[0]) {
        wpstream_t *new_array =
            realloc(ret->items, (ret->count + 1) * sizeof(wpstream_t));
        if (!new_array) {
          perror("wmenu-mixer.realloc: ");
          goto err;
        }
        ret->items = new_array;
        ret->items[ret->count] = curr;
        ret->count++;
      }
      curr.id = 0;
      curr.application_name[0] = '\0';
    }
  }
  pclose(pipe);
  return ret;
err:
  free(ret->items);
  free(ret);
  pclose(pipe);
  return NULL;
}
void get_volume(wpstream_t *stream) {
  char *out;
  char cmd[64];
  sprintf(cmd, PWCLI_GETVOLUME " %u", stream->id);
  out = exec_cmd(cmd);
  if (!out)
      return;
  char *muted = strstr(out, "[MUTED]");
  stream->muted = false;
  if (muted) {
    stream->muted = true;
    *(muted - 1) = '\0';
  }
  strncpy(stream->volume, strchr(out, ' ') + 1, 9);
  free(out);
}
char *wmenu_constr_command(char *items) {
  char *ret;
  asprintf(&ret,
           "echo \"%s\" | wmenu -N \"%s\" -n \"%s\" -S \"%s\" -s \"%s\" -p "
           "\"%s\" -M \"%s\" -m \"%s\"",
           items, WM_BG, WM_FG, WM_SBG, WM_SFG, WM_PT, WM_PBG, WM_PFG);
  return ret;
}
char *wmenu_streams_to_str(wpstreamarray_t *streams) {
  const size_t approx_size = (streams->count + 1) * 128;
  size_t alloc_size = approx_size;
  size_t total_len = 0;
  char *ret = malloc(approx_size * sizeof(char));
  char *new_str;
  if (!ret) {
    perror("wmenu-mixer.malloc: ");
    return NULL;
  }
  char *curr = ret;
  size_t len;
  for (size_t i = 0; i < streams->count; i++) {
    len = strlen(streams->items[i].application_name);
    if (total_len + len + (i > 0 ? 1 : 0) + 1 >= alloc_size) {
      alloc_size = alloc_size + approx_size;
      new_str = realloc(ret, alloc_size);
      if (!new_str) {
        perror("wmenu-mixer.realloc: ");
        free(ret);
        return NULL;
      }
      ret = new_str;
      curr = ret + total_len;
    }
    if (i > 0) {
      *curr++ = '\n';
      total_len++;
    }
    memcpy(curr, streams->items[i].application_name, len);
    curr += len;
    total_len += len;
  }
  *curr = '\0';
  return ret;
}
wpstream_t *getwpstream_from_name(const char *selected,
                                  wpstreamarray_t *streams) {
  for (size_t i = 0; i < streams->count; i++) {
    if (strncmp(selected, streams->items[i].application_name, STR_MAX) == 0)
      return &(streams->items[i]);
  }
  return NULL;
}
bool set_volume(wpstream_t *stream, enum volume vol) {
  char *cmd = NULL, *out = NULL;
  if (!stream)
    goto err;
  switch (vol) {
  case UP:
    asprintf(&cmd, "%s %u %d%%+", PWCLI_SETVOLUME, stream->id, INCR_DECR);
    break;
  case DOWN:
    asprintf(&cmd, "%s %u %d%%-", PWCLI_SETVOLUME, stream->id, INCR_DECR);
    break;
  }
  if (!cmd)
      goto err;
  out = exec_cmd(cmd);
  if (!out || *out != '\0')
    goto err;
  free(cmd);
  free(out);
  return true;
err:
  free(cmd);
  free(out);
  return false;
}
bool toggle_mute(wpstream_t *stream) {
  char *cmd = NULL, *out = NULL;
  if (!stream)
    goto err;
  asprintf(&cmd, "%s %u toggle", PWCLI_TOGGLEMUTE, stream->id);
  if (!cmd)
      goto err;
  out = exec_cmd(cmd);
  if (!out || *out != '\0')
    goto err;
  free(cmd);
  free(out);
  return true;
err:
  free(cmd);
  free(out);
  return false;
}
bool volume_submenu(wpstream_t *selected) {
  if (!selected)
    return true;
  char *cmd = NULL, *choice = NULL;
  char *prompt = calloc(STR_MAX, sizeof(char));
  enum volume prev_choice = UP;
  get_volume(selected);
  while (true) {
    if (prev_choice == UP) {
      sprintf(prompt, "+\n-\nToggle Mute\nBack\n---------\nCurrent: %s%s",
              get_percent(selected->volume),
              selected->muted ? "\n󰝟  muted" : "");
    } else {
      sprintf(prompt, "-\n+\nToggle Mute\nBack\n---------\nCurrent: %s%s",
              get_percent(selected->volume),
              selected->muted ? "\n󰝟  muted" : "");
    }
    cmd = wmenu_constr_command(prompt);
    if (!cmd)
        goto err;
    choice = exec_cmd(cmd);
    if (!choice)
        goto err;
    if (strncmp(choice, "Back", STR_MAX) == 0) {
      goto err;
    } else if (strncmp(choice, "+", STR_MAX) == 0) {
      set_volume(selected, UP);
      get_volume(selected);
      prev_choice = UP;
    } else if (strncmp(choice, "-", STR_MAX) == 0) {
      set_volume(selected, DOWN);
      get_volume(selected);
      prev_choice = DOWN;
    } else if (strncmp(choice, "Toggle Mute", STR_MAX) == 0) {
      toggle_mute(selected);
      get_volume(selected);
    } else {
      break;
    }
    free(cmd);
    free(choice);
  }
  free(cmd);
  free(choice);
  free(prompt);
  return true;
err:
  free(cmd);
  free(choice);
  free(prompt);
  return false;
}
wpstreamarray_t *wmenu_run(wpstreamarray_t *streams) {
  bool wmenu_should_exit = false;
  char *list_items = NULL, *cmd = NULL, *selected = NULL;
  if (streams->count < 1) {
    cmd = wmenu_constr_command("No Apps Found!\n");
    if (!cmd)
        return streams;
    free(exec_cmd(cmd));
    free(cmd);
    return streams;
  }
  while (!wmenu_should_exit) {
    list_items = wmenu_streams_to_str(streams);
    cmd = wmenu_constr_command(list_items);
    selected = exec_cmd(cmd);
    wmenu_should_exit =
        volume_submenu(getwpstream_from_name(selected, streams));
    free(cmd);
    free(list_items);
    free(selected);
  }
  return streams;
}
int main(int argc, char **argv) {
  wpstreamarray_t *streams = wpgetstreams();
  streams = wmenu_run(streams);
  free(streams->items);
  free(streams);
  return 0;
}
