
#include "protokol.h"

#include <ctype.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void dyn_pole_posun_dopredu(pole_t *p, size_t okolko) {
  if (!p || okolko == 0) {
    return;
  }

  if (okolko >= (size_t)p->aktual_pocet) {
    p->aktual_pocet = 0;
    if (p->max_pocet > 0)
      p->pole[0] = '\0';
    return;
  }

  size_t zostatok = (size_t)p->aktual_pocet - okolko;

  memmove(p->pole, p->pole + okolko, zostatok);

  p->aktual_pocet = zostatok;
  p->pole[p->aktual_pocet] = '\0';
}

pole_t *dyn_pole_init() {
  pole_t *p = calloc(1, sizeof(pole_t));

  if (p == NULL) {
    perror("Chyba alokovanie pre pole");
    return NULL;
  }

  p->aktual_pocet = 0;
  p->max_pocet = 50;
  p->pole = calloc(p->max_pocet, sizeof(char));

  if (p->pole == NULL) {
    free(p);
    perror("Chyba alokacie pole pola");
    return NULL;
  }

  return p;
}
void dyn_pole_destroy(pole_t *p) {
  free(p->pole);
  free(p);
}
bool dyn_pole_zvac(pole_t *p) {
  int nova = p->max_pocet + 50;
  char *temp = realloc(p->pole, nova * sizeof(char));

  if (temp == NULL) {
    perror("Chyba zvacsenia dyn pola");
    return false;
  }
  p->max_pocet = nova;
  p->pole = temp;
  return true;
}
bool sloha_zvac(Sloha *s) {
  int nova = s->max_pocet + 50;
  char *temp = realloc(s->text, nova * sizeof(char));

  if (temp == NULL) {
    perror("Chyba zvacsenia sloha text");
    return false;
  }
  s->max_pocet = nova;
  s->text = temp;
  return true;
}

Sloha *sloha_init() {
  Sloha *s = calloc(1, sizeof(Sloha));
  if (s == NULL) {
    perror("Nedostatok pamate chyba sloha");
    return NULL;
  }

  s->akt_lenght = 0;
  s->cislo = 0;
  s->max_pocet = 100;
  s->text = calloc(s->max_pocet, sizeof(char));

  if (s->text == NULL) {
    perror("Chyba alokovania sloha text");
    return NULL;
  }

  return s;
}
static void sloha_clear(Sloha *s) {
  if (!s)
    return;
  free(s->text);
  s->text = NULL;
}

void sloha_destroy(Sloha *s) {
  sloha_clear(s);
  free(s);
}

Piesen *piesen_init() {
  Piesen *p = calloc(1, sizeof(Piesen));
  if (p == NULL) {
    perror("Chyba alokovania pre piesen");
    return NULL;
  }
  p->akt_pocet_sloh = 0;
  p->max_pocet = 5;
  p->id = 0;
  p->slohy = calloc(p->max_pocet, sizeof(Sloha));

  if (p->slohy == NULL) {
    perror("Chyba alokovanie pre piesen slohy");
    free(p);
    return NULL;
  }

  return p;
}

bool piesen_zvac(Piesen *p) {
  int nova = p->max_pocet + 5;
  Sloha *temp = realloc(p->slohy, nova * sizeof(Sloha));

  if (temp == NULL) {
    perror("Chyba zvacsenia piesne slohy");
    return false;
  }
  memset(temp + p->max_pocet, 0, 5 * sizeof(Sloha));
  p->max_pocet = nova;
  p->slohy = temp;
  return true;
}

static void piesen_clear(Piesen *p) {
  if (!p)
    return;
  for (int i = 0; i < p->akt_pocet_sloh; i++)
    sloha_clear(&p->slohy[i]);
  free(p->slohy);
  p->slohy = NULL;
}
void piesen_destroy(Piesen *p) {
  piesen_clear(p);
  free(p);
}

DatabazaPiesni *db_init() {
  DatabazaPiesni *db = calloc(1, sizeof(DatabazaPiesni));
  if (db == NULL) {
    perror("Chyba alokacie pre db");
    return NULL;
  }
  db->akt_pocet = 0;
  db->max_pocet = 5;
  db->piesne = calloc(db->max_pocet, sizeof(Piesen));
  if (db->piesne == NULL) {
    perror("Chyba alokovania pre db piesne");
    free(db);
    return NULL;
  }
  return db;
}

bool db_zvac(DatabazaPiesni *db) {
  int nova = db->max_pocet + 5;
  Piesen *temp = realloc(db->piesne, nova * sizeof(Piesen));

  if (temp == NULL) {
    perror("Chyba zvacsenia db piesne");
    return false;
  }
  memset(temp + db->max_pocet, 0, 5 * sizeof(Piesen));
  db->max_pocet = nova;
  db->piesne = temp;
  return true;
}

void db_destroy(DatabazaPiesni *db) {
  if (!db) {
    return;
  }
  for (int i = 0; i < db->akt_pocet; i++) {
    piesen_clear(&db->piesne[i]);
  }
  free(db->piesne);
  free(db);
}

void nahrad_vsetky_znaky(char *s, char hladaj, char nahrad) {
  while ((s = strchr(s, hladaj)) != NULL) {
    *s = nahrad;
    s++;
  }
}

// Nájde najbližší príkaz "%$<cislo>..." (ignoruje falošné "%$$" z konca slohy "%%%$$")
static char *najdi_prikaz(const char *buf) {
  const char *p = buf;
  while ((p = strstr(p, "%$")) != NULL) {
    if (isdigit((unsigned char)p[2]) || p[2] == '-') {
      return (char *)p;
    }
    p += 2;
  }
  return NULL;
}

void *parser_worker(void *arg) {
  worker_protokol_t *wp = arg;
  Wifi_chladnicka_t *wifi_chld = wp->chladnicka;
  StavPremietania *premietac_chld = wp->stav;
  pole_t *dyn_pole = dyn_pole_init();
  bool prijimam_piesen = false;
  int cislo_piesne = 0;

  while (atomic_load(&wifi_chld->pracuj)) {
    pthread_mutex_lock(&wifi_chld->mutex);

    while (wifi_chld->aktual_znak == 0 &&
           !atomic_load(&wifi_chld->odpojeny) &&
           atomic_load(&wifi_chld->pracuj)) {
      pthread_cond_wait(&wifi_chld->kontroluj, &wifi_chld->mutex);
    }

    if (!atomic_load(&wifi_chld->pracuj)) {
      pthread_mutex_unlock(&wifi_chld->mutex);
      break;
    }

    if (atomic_exchange(&wifi_chld->odpojeny, false)) {
      wifi_chld->aktual_znak = 0;
      pthread_mutex_unlock(&wifi_chld->mutex);

      prijimam_piesen = false;
      cislo_piesne = 0;
      dyn_pole->aktual_pocet = 0;
      if (dyn_pole->max_pocet > 0) {
        dyn_pole->pole[0] = '\0';
      }

      atomic_store(&premietac_chld->bezi, false);
      atomic_store(&premietac_chld->blackscreen, false);
      pthread_mutex_lock(&premietac_chld->mutex);
      premietac_chld->akt_cislo_piesne = 0;
      premietac_chld->akt_cislo_slohy = 1;
      db_destroy(premietac_chld->db);
      premietac_chld->db = db_init();
      pthread_mutex_unlock(&premietac_chld->mutex);
      continue;
    }

    int len = wifi_chld->aktual_znak;
    while (dyn_pole->aktual_pocet + len >= dyn_pole->max_pocet) {
      if (!dyn_pole_zvac(dyn_pole)) {
        atomic_store(&wifi_chld->pracuj, 0);
        pthread_mutex_unlock(&wifi_chld->mutex);
        dyn_pole_destroy(dyn_pole);
        pthread_exit(NULL);
      }
    }

    memcpy(dyn_pole->pole + dyn_pole->aktual_pocet, wifi_chld->nacitane, len);
    wifi_chld->aktual_znak = 0;
    dyn_pole->aktual_pocet += len;

    pthread_mutex_unlock(&wifi_chld->mutex);
    if (dyn_pole->aktual_pocet >= dyn_pole->max_pocet) {
      if (!dyn_pole_zvac(dyn_pole)) {
        dyn_pole_destroy(dyn_pole);
        atomic_store(&wifi_chld->pracuj, 0);
        pthread_exit(NULL);
      }
    }
    dyn_pole->pole[dyn_pole->aktual_pocet] = '\0';
    printf("COPY: %s\n", dyn_pole->pole);

    // Spracuj všetky kompletné správy v bufferi v správnom poradí
    while (dyn_pole->aktual_pocet > 0) {
      char *cmd_pos = najdi_prikaz(dyn_pole->pole);
      char *prep_pos = strstr(dyn_pole->pole, "%|");
      char *sloha_pos = prijimam_piesen ? strstr(dyn_pole->pole, "$$") : NULL;

      // Vyber najbližšiu správu od začiatku buffera
      enum { TYP_ZIADNY, TYP_PRIKAZ, TYP_PREPNUTIE, TYP_SLOHA } typ = TYP_ZIADNY;
      char *najblizsi = NULL;

      if (cmd_pos != NULL) {
        najblizsi = cmd_pos;
        typ = TYP_PRIKAZ;
      }
      if (prep_pos != NULL && (najblizsi == NULL || prep_pos < najblizsi)) {
        najblizsi = prep_pos;
        typ = TYP_PREPNUTIE;
      }
      if (sloha_pos != NULL && (najblizsi == NULL || sloha_pos < najblizsi)) {
        najblizsi = sloha_pos;
        typ = TYP_SLOHA;
      }

      if (typ == TYP_ZIADNY) {
        break;
      }

      if (typ == TYP_SLOHA) {
        char *koniec_cisla = strstr(sloha_pos + 2, "$$");
        if (koniec_cisla == NULL) {
          break;
        }
        char *koniec_textu = strstr(koniec_cisla + 2, "%%%");
        if (koniec_textu == NULL) {
          break;
        }

        size_t rozdiel_pri_cisle = (size_t)(koniec_cisla + 2 - sloha_pos);
        char temp[30] = {0};
        if (rozdiel_pri_cisle >= sizeof(temp)) {
          fprintf(stderr, "Zly format slohy (prilis dlhe cislo)\n");
          dyn_pole_posun_dopredu(dyn_pole, (size_t)(koniec_textu + 3 - dyn_pole->pole));
          continue;
        }
        memcpy(temp, sloha_pos, rozdiel_pri_cisle);
        temp[rozdiel_pri_cisle] = '\0';

        int cislo_slohy = 0;
        if (sscanf(temp, "$$%d$$", &cislo_slohy) != 1) {
          fprintf(stderr, "Zly format chyba pri slohe: '%s'\n", temp);
          dyn_pole_posun_dopredu(dyn_pole, (size_t)(koniec_textu + 3 - dyn_pole->pole));
          continue;
        }

        int dlzka_textu = (int)(koniec_textu - (koniec_cisla + 2));
        Sloha *s = sloha_init();
        if (s == NULL) {
          dyn_pole_destroy(dyn_pole);
          atomic_store(&wifi_chld->pracuj, 0);
          pthread_exit(NULL);
        }

        while (s->max_pocet <= dlzka_textu + 1) {
          if (!sloha_zvac(s)) {
            sloha_destroy(s);
            dyn_pole_destroy(dyn_pole);
            atomic_store(&wifi_chld->pracuj, 0);
            pthread_exit(NULL);
          }
        }
        memcpy(s->text, koniec_cisla + 2, dlzka_textu);
        s->akt_lenght = dlzka_textu;
        s->text[s->akt_lenght] = '\0';
        s->cislo = cislo_slohy;
        nahrad_vsetky_znaky(s->text, '^', '\n');
        printf("[parser] sloha %d piesen %d:%s\n", cislo_slohy, cislo_piesne,
               s->text);

        pthread_mutex_lock(&premietac_chld->mutex);
        bool nasiel = false;
        for (int i = 0; i < premietac_chld->db->akt_pocet; i++) {
          if (premietac_chld->db->piesne[i].id == cislo_piesne) {
            Piesen *najdena = &premietac_chld->db->piesne[i];
            while (najdena->max_pocet - 1 <= najdena->akt_pocet_sloh) {
              piesen_zvac(najdena);
            }
            najdena->slohy[najdena->akt_pocet_sloh] = *s;
            s->text = NULL;
            najdena->akt_pocet_sloh++;
            nasiel = true;
            pthread_mutex_unlock(&premietac_chld->mutex);
            break;
          }
        }
        if (!nasiel) {
          pthread_mutex_unlock(&premietac_chld->mutex);
          Piesen *p = piesen_init();
          p->id = cislo_piesne;
          p->slohy[p->akt_pocet_sloh] = *s;
          s->text = NULL;
          p->akt_pocet_sloh++;
          pthread_mutex_lock(&premietac_chld->mutex);
          while (premietac_chld->db->max_pocet - 1 <=
                 premietac_chld->db->akt_pocet) {
            db_zvac(premietac_chld->db);
          }
          premietac_chld->db->piesne[premietac_chld->db->akt_pocet] = *p;
          p->slohy = NULL;
          premietac_chld->db->akt_pocet++;
          pthread_mutex_unlock(&premietac_chld->mutex);
          free(p);
        }
        free(s);
        size_t offset = (size_t)((koniec_textu + 3) - dyn_pole->pole);
        dyn_pole_posun_dopredu(dyn_pole, offset);
        continue;
      }

      if (typ == TYP_PREPNUTIE) {
        char *prepnutie_koniec = strstr(prep_pos + 2, "|%");
        if (prepnutie_koniec == NULL) {
          break;
        }
        size_t dlzka_copy = (size_t)((prepnutie_koniec + 2) - prep_pos);
        char tempor[30] = {0};
        if (dlzka_copy >= sizeof(tempor)) {
          fprintf(stderr, "Zly format pri prepinani (prilis dlhy)\n");
          dyn_pole_posun_dopredu(dyn_pole, (size_t)((prepnutie_koniec + 2) - dyn_pole->pole));
          continue;
        }
        memcpy(tempor, prep_pos, dlzka_copy);
        tempor[dlzka_copy] = '\0';

        int32_t prep_songa = 0;
        int32_t prep_strofa = 1;
        if (sscanf(tempor, "%%|%d|%d|%%", &prep_songa, &prep_strofa) != 2) {
          fprintf(stderr, "Chyba parsovania zly format pri prepinani: '%s'\n", tempor);
          dyn_pole_posun_dopredu(dyn_pole, (size_t)((prepnutie_koniec + 2) - dyn_pole->pole));
          continue;
        }

        pthread_mutex_lock(&premietac_chld->mutex);
        premietac_chld->akt_cislo_piesne = prep_songa;
        premietac_chld->akt_cislo_slohy = prep_strofa;
        pthread_mutex_unlock(&premietac_chld->mutex);

        size_t offset = (size_t)((prepnutie_koniec + 2) - dyn_pole->pole);
        dyn_pole_posun_dopredu(dyn_pole, offset);
        continue;
      }

      // typ == TYP_PRIKAZ
      char *koniec_skuska = strstr(cmd_pos + 2, "$%");
      if (koniec_skuska == NULL) {
        break;
      }
      koniec_skuska += 2;
      size_t dlzka_odpoctu = (size_t)(koniec_skuska - cmd_pos);
      char prikaz[30] = {0};
      if (dlzka_odpoctu >= sizeof(prikaz)) {
        fprintf(stderr, "Zly format prikazu (prilis dlhy)\n");
        dyn_pole_posun_dopredu(dyn_pole, (size_t)(koniec_skuska - dyn_pole->pole));
        continue;
      }
      memcpy(prikaz, cmd_pos, dlzka_odpoctu);
      prikaz[dlzka_odpoctu] = '\0';

      int a = 0;
      if (sscanf(prikaz, "%%$%d$%d$%%", &a, &cislo_piesne) != 2) {
        fprintf(stderr, "Chyba priradenia prikazov zly format: '%s'\n", prikaz);
        dyn_pole_posun_dopredu(dyn_pole, (size_t)(koniec_skuska - dyn_pole->pole));
        continue;
      }

      prijimam_piesen = false;
      switch (a) {
      case 1:
        atomic_store(&premietac_chld->bezi, true);
        break;
      case 2:
        atomic_store(&premietac_chld->bezi, false);
        break;
      case 3:
        prijimam_piesen = true;
        break;
      case 4:
        atomic_store(&premietac_chld->blackscreen, true);
        break;
      case 5:
        atomic_store(&premietac_chld->blackscreen, false);
        break;
      }
      dyn_pole_posun_dopredu(dyn_pole, (size_t)(koniec_skuska - dyn_pole->pole));
    }
  }

  dyn_pole_destroy(dyn_pole);
  pthread_exit(NULL);
}
