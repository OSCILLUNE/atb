/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EMUPLER_STUDIO_WAV_H
#define EMUPLER_STUDIO_WAV_H
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/stat.h>
#include <stdatomic.h>
enum { STUDIO_NAME=255 };
typedef struct {
  uint64_t data, frames;
  unsigned rate, channels;
} StudioWav;
bool studio_wav_name(const char *n);
int studio_wav_open(int dir,const char *name,StudioWav *w,struct stat *identity);
bool studio_same_file(int dir,const char *name,const struct stat *identity);
int studio_wav_trim(int dir,const char *source,const struct stat *identity,
                    uint64_t from,uint64_t to,const atomic_bool *cancel,
                    char out[STUDIO_NAME+1]);
int studio_wav_trim_replace(int dir,const char *source,const struct stat *identity,
                            uint64_t from,uint64_t to,const atomic_bool *cancel,
                            char out[STUDIO_NAME+1]);
bool studio_pread(int fd,void *buf,size_t count,uint64_t offset);
#endif
