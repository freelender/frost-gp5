#ifndef FROST_PARAMETRIC_EQ_H
#define FROST_PARAMETRIC_EQ_H
/* 48 kHz; SHELVES, then Q/Shape, FREQ Hz, GAIN dB per band. */
#include "../../engine/peq_controls.h"
enum { FROST_PEQ_BELL, FROST_PEQ_LOW_SHELF, FROST_PEQ_HIGH_SHELF };
typedef struct {
    float z[2];
    float last[4];
    float g;
    float a;
    float m[3];
    unsigned valid;
} FrostParametricEqBand;
typedef struct {
    FrostParametricEqBand band[3];
    unsigned tick;
} FrostParametricEq;
/* Cortex-M4 slot storage is 152 bytes; do not grow its shared union. */
typedef char FrostParametricEqFitsSlot[(sizeof(FrostParametricEq) <= 152u) ? 1 : -1];
void frost_parametric_eq_reset(FrostParametricEq *s);
float frost_parametric_eq_sample(FrostParametricEq *s, float x, const float *p);
void frost_parametric_eq_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_peq1_sample(FrostParametricEq *s, float x, const float *p);
void frost_peq1_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_peq2_sample(FrostParametricEq *s, float x, const float *p);
void frost_peq2_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_lh_shelf_sample(FrostParametricEq *s, float x, const float *p);
void frost_lh_shelf_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
typedef struct {
    float z[7][2];
    float gain[7];
    float amplitude[7];
    unsigned tick;
} FrostGraphicEq;
void frost_graphic_eq_reset(FrostGraphicEq *s);
float frost_ge3_sample(FrostGraphicEq *s, float x, const float *p);
void frost_ge3_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_ge5_sample(FrostGraphicEq *s, float x, const float *p);
void frost_ge5_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_ge7_sample(FrostGraphicEq *s, float x, const float *p);
void frost_ge7_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_cali_eq_alias_sample(FrostGraphicEq *s, float x, const float *p);
void frost_cali_eq_alias_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
float frost_basseq_alias_sample(FrostGraphicEq *s, float x, const float *p);
void frost_basseq_alias_block(
    void *state, const float *x, float *y, unsigned n, const float *p, const float *p_start);
#endif
