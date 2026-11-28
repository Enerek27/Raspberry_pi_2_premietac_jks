#pragma once

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define WIFI_PORT 2020

typedef struct {

  pthread_mutex_t mutex;
  pthread_cond_t zapisuj;
  pthread_cond_t kontroluj;
  atomic_bool pracuj;
  atomic_bool odpojeny;
  char *nacitane;
  int max_znakov;
  int aktual_znak;

} Wifi_chladnicka_t;

bool navis_chladnicku(Wifi_chladnicka_t *ch);
void *wifi_worker(void *arg);