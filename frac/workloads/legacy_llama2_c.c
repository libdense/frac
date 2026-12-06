/*
 * legacy_llama2_c.c — Standard Unmodified Legacy C Llama-2 Transformer Inference
 *
 * Pure standard C99/POSIX implementation of the Llama-2 transformer architecture
 * (RMSNorm, RoPE rotary positional embeddings, Multi-Head / Grouped-Query Causal
 * Self-Attention with KV-Cache, SwiGLU Feed-Forward Network, and mmap weights).
 * Contains zero Softspace-specific headers, intrinsics, or modifications.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>

typedef struct {
    int dim;
    int hidden_dim;
    int n_layers;
    int n_heads;
    int n_kv_heads;
    int vocab_size;
    int seq_len;
} Config;

typedef struct {
    float *token_embedding_table; // (vocab_size, dim)
    float *rms_att_weight;        // (layer, dim)
    float *rms_ffn_weight;        // (layer, dim)
    float *wq;                    // (layer, dim, n_heads * head_size)
    float *wk;                    // (layer, dim, n_kv_heads * head_size)
    float *wv;                    // (layer, dim, n_kv_heads * head_size)
    float *wo;                    // (layer, n_heads * head_size, dim)
    float *w1;                    // (layer, hidden_dim, dim)
    float *w2;                    // (layer, dim, hidden_dim)
    float *w3;                    // (layer, hidden_dim, dim)
    float *rms_final_weight;      // (dim,)
    float *wcls;                  // (vocab_size, dim)
} TransformerWeights;

typedef struct {
    float *x;           // (dim,)
    float *xb;          // (dim,)
    float *xb2;         // (dim,)
    float *hb;          // (hidden_dim,)
    float *hb2;         // (hidden_dim,)
    float *q;           // (dim,)
    float *k;           // (kv_dim,)
    float *v;           // (kv_dim,)
    float *att;         // (n_heads, seq_len)
    float *logits;      // (vocab_size,)
    float *key_cache;   // (layer, seq_len, kv_dim)
    float *value_cache; // (layer, seq_len, kv_dim)
} RunState;

typedef struct {
    Config config;
    TransformerWeights weights;
    RunState state;
    int fd;
    float *data;
    size_t file_size;
    int mapped;
} Transformer;

static void malloc_run_state(RunState *s, const Config *p) {
    int kv_dim = (p->dim * p->n_kv_heads) / p->n_heads;
    s->x = (float *)calloc((size_t)p->dim, sizeof(float));
    s->xb = (float *)calloc((size_t)p->dim, sizeof(float));
    s->xb2 = (float *)calloc((size_t)p->dim, sizeof(float));
    s->hb = (float *)calloc((size_t)p->hidden_dim, sizeof(float));
    s->hb2 = (float *)calloc((size_t)p->hidden_dim, sizeof(float));
    s->q = (float *)calloc((size_t)p->dim, sizeof(float));
    s->key_cache = (float *)calloc((size_t)(p->n_layers * p->seq_len * kv_dim), sizeof(float));
    s->value_cache = (float *)calloc((size_t)(p->n_layers * p->seq_len * kv_dim), sizeof(float));
    s->att = (float *)calloc((size_t)(p->n_heads * p->seq_len), sizeof(float));
    s->logits = (float *)calloc((size_t)p->vocab_size, sizeof(float));
    if (!s->x || !s->xb || !s->xb2 || !s->hb || !s->hb2 || !s->q ||
        !s->key_cache || !s->value_cache || !s->att || !s->logits) {
        fprintf(stderr, "RunState allocation failed\n");
        exit(EXIT_FAILURE);
    }
}

static void free_run_state(RunState *s) {
    free(s->x);
    free(s->xb);
    free(s->xb2);
    free(s->hb);
    free(s->hb2);
    free(s->q);
    free(s->att);
    free(s->logits);
    free(s->key_cache);
    free(s->value_cache);
}

static void memory_map_weights(TransformerWeights *w, const Config *p, float *ptr, int shared_weights) {
    int head_size = p->dim / p->n_heads;
    size_t n_layers = (size_t)p->n_layers;
    w->token_embedding_table = ptr;
    ptr += (size_t)p->vocab_size * (size_t)p->dim;
    w->rms_att_weight = ptr;
    ptr += n_layers * (size_t)p->dim;
    w->wq = ptr;
    ptr += n_layers * (size_t)p->dim * (size_t)(p->n_heads * head_size);
    w->wk = ptr;
    ptr += n_layers * (size_t)p->dim * (size_t)(p->n_kv_heads * head_size);
    w->wv = ptr;
    ptr += n_layers * (size_t)p->dim * (size_t)(p->n_kv_heads * head_size);
    w->wo = ptr;
    ptr += n_layers * (size_t)(p->n_heads * head_size) * (size_t)p->dim;
    w->rms_ffn_weight = ptr;
    ptr += n_layers * (size_t)p->dim;
    w->w1 = ptr;
    ptr += n_layers * (size_t)p->dim * (size_t)p->hidden_dim;
    w->w2 = ptr;
    ptr += n_layers * (size_t)p->hidden_dim * (size_t)p->dim;
    w->w3 = ptr;
    ptr += n_layers * (size_t)p->dim * (size_t)p->hidden_dim;
    w->rms_final_weight = ptr;
    ptr += (size_t)p->dim;
    /* skip legacy freq_cis_real and freq_cis_imag if unshared negative vocab not used */
    w->wcls = shared_weights ? w->token_embedding_table : ptr;
}

static void build_transformer(Transformer *t, const char *checkpoint_path) {
    FILE *file = fopen(checkpoint_path, "rb");
    if (!file) {
        fprintf(stderr, "Cannot open checkpoint %s\n", checkpoint_path);
        exit(EXIT_FAILURE);
    }
    if (fread(&t->config, sizeof(Config), 1, file) != 1) {
        exit(EXIT_FAILURE);
    }
    int shared_weights = (t->config.vocab_size > 0) ? 1 : 0;
    if (t->config.vocab_size < 0) t->config.vocab_size = -t->config.vocab_size;
    fseek(file, 0, SEEK_END);
    long fsz = ftell(file);
    fclose(file);

    t->file_size = (size_t)fsz;
    t->fd = open(checkpoint_path, O_RDONLY);
    if (t->fd < 0) exit(EXIT_FAILURE);

    void *m = mmap(NULL, t->file_size, PROT_READ, MAP_PRIVATE, t->fd, 0);
    if (m != MAP_FAILED) {
        t->data = (float *)m;
        t->mapped = 1;
    } else {
        t->data = (float *)malloc(t->file_size);
        if (!t->data) exit(EXIT_FAILURE);
        lseek(t->fd, 0, SEEK_SET);
        size_t got = 0;
        while (got < t->file_size) {
            ssize_t r = read(t->fd, ((uint8_t *)t->data) + got, t->file_size - got);
            if (r <= 0) break;
            got += (size_t)r;
        }
        t->mapped = 0;
    }

    float *weights_ptr = t->data + (sizeof(Config) / sizeof(float));
    memory_map_weights(&t->weights, &t->config, weights_ptr, shared_weights);
    malloc_run_state(&t->state, &t->config);
}

static void free_transformer(Transformer *t) {
    if (t->mapped && t->data != MAP_FAILED) {
        munmap(t->data, t->file_size);
    } else {
        free(t->data);
    }
    if (t->fd >= 0) close(t->fd);
    free_run_state(&t->state);
}

static void rmsnorm(float *o, const float *x, const float *weight, int size) {
    float ss = 0.0f;
    for (int j = 0; j < size; j++) {
        ss += x[j] * x[j];
    }
    ss /= (float)size;
    ss += 1e-5f;
    ss = 1.0f / sqrtf(ss);
    for (int j = 0; j < size; j++) {
        o[j] = weight[j] * (ss * x[j]);
    }
}

static void softmax(float *x, int size) {
    float max_val = x[0];
    for (int i = 1; i < size; i++) {
        if (x[i] > max_val) max_val = x[i];
    }
    float sum = 0.0f;
    for (int i = 0; i < size; i++) {
        x[i] = expf(x[i] - max_val);
        sum += x[i];
    }
    for (int i = 0; i < size; i++) {
        x[i] /= sum;
    }
}

static void matmul(float *xout, const float *x, const float *w, int n, int d) {
    for (int i = 0; i < d; i++) {
        float val = 0.0f;
        const float *wi = w + (size_t)i * (size_t)n;
        for (int j = 0; j < n; j++) {
            val += wi[j] * x[j];
        }
        xout[i] = val;
    }
}

static float *forward(Transformer *transformer, int token, int pos) {
    Config *p = &transformer->config;
    TransformerWeights *w = &transformer->weights;
    RunState *s = &transformer->state;
    float *x = s->x;
    int dim = p->dim;
    int kv_dim = (p->dim * p->n_kv_heads) / p->n_heads;
    int kv_mul = p->n_heads / p->n_kv_heads;
    int hidden_dim = p->hidden_dim;
    int head_size = dim / p->n_heads;

    memcpy(x, w->token_embedding_table + (size_t)token * (size_t)dim, (size_t)dim * sizeof(float));

    for (int l = 0; l < p->n_layers; l++) {
        rmsnorm(s->xb, x, w->rms_att_weight + (size_t)l * (size_t)dim, dim);

        int loff = l * p->seq_len * kv_dim;
        s->k = s->key_cache + loff + pos * kv_dim;
        s->v = s->value_cache + loff + pos * kv_dim;

        matmul(s->q, s->xb, w->wq + (size_t)l * (size_t)dim * (size_t)dim, dim, dim);
        matmul(s->k, s->xb, w->wk + (size_t)l * (size_t)dim * (size_t)kv_dim, dim, kv_dim);
        matmul(s->v, s->xb, w->wv + (size_t)l * (size_t)dim * (size_t)kv_dim, dim, kv_dim);

        /* RoPE relative positional encoding */
        for (int i = 0; i < dim; i += 2) {
            int head_dim = i % head_size;
            float freq = 1.0f / powf(10000.0f, (float)head_dim / (float)head_size);
            float val = (float)pos * freq;
            float fcr = cosf(val);
            float fci = sinf(val);
            int rotn = (i < kv_dim) ? 2 : 1;
            for (int v = 0; v < rotn; v++) {
                float *vec = (v == 0) ? s->q : s->k;
                float v0 = vec[i];
                float v1 = vec[i + 1];
                vec[i]     = v0 * fcr - v1 * fci;
                vec[i + 1] = v0 * fci + v1 * fcr;
            }
        }

        /* Multi-head causal attention over live KV-cache */
        float inv_sqrt_hs = 1.0f / sqrtf((float)head_size);
        for (int h = 0; h < p->n_heads; h++) {
            float *q = s->q + h * head_size;
            float *att = s->att + h * p->seq_len;
            for (int t = 0; t <= pos; t++) {
                float *k = s->key_cache + loff + t * kv_dim + (h / kv_mul) * head_size;
                float score = 0.0f;
                for (int i = 0; i < head_size; i++) {
                    score += q[i] * k[i];
                }
                att[t] = score * inv_sqrt_hs;
            }
            softmax(att, pos + 1);

            float *xb = s->xb + h * head_size;
            memset(xb, 0, (size_t)head_size * sizeof(float));
            for (int t = 0; t <= pos; t++) {
                float *v = s->value_cache + loff + t * kv_dim + (h / kv_mul) * head_size;
                float a = att[t];
                for (int i = 0; i < head_size; i++) {
                    xb[i] += a * v[i];
                }
            }
        }

        matmul(s->xb2, s->xb, w->wo + (size_t)l * (size_t)dim * (size_t)dim, dim, dim);
        for (int i = 0; i < dim; i++) x[i] += s->xb2[i];

        /* SwiGLU FFN */
        rmsnorm(s->xb, x, w->rms_ffn_weight + (size_t)l * (size_t)dim, dim);
        matmul(s->hb, s->xb, w->w1 + (size_t)l * (size_t)dim * (size_t)hidden_dim, dim, hidden_dim);
        matmul(s->hb2, s->xb, w->w3 + (size_t)l * (size_t)dim * (size_t)hidden_dim, dim, hidden_dim);
        for (int i = 0; i < hidden_dim; i++) {
            float val = s->hb[i];
            val *= (1.0f / (1.0f + expf(-val)));
            val *= s->hb2[i];
            s->hb[i] = val;
        }
        matmul(s->xb, s->hb, w->w2 + (size_t)l * (size_t)dim * (size_t)hidden_dim, hidden_dim, dim);
        for (int i = 0; i < dim; i++) x[i] += s->xb[i];
    }

    rmsnorm(x, x, w->rms_final_weight, dim);
    matmul(s->logits, x, w->wcls, p->dim, p->vocab_size);
    return s->logits;
}

static int sample_argmax(const float *probabilities, int n) {
    int max_i = 0;
    float max_p = probabilities[0];
    for (int i = 1; i < n; i++) {
        if (probabilities[i] > max_p) {
            max_i = i;
            max_p = probabilities[i];
        }
    }
    return max_i;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <checkpoint.bin> [-n steps] [-i prompt]\n", argv[0]);
        return 1;
    }
    const char *checkpoint_path = argv[1];
    int steps = 40;
    const char *prompt = "Softspace";

    for (int i = 2; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "-n") == 0) steps = atoi(argv[i + 1]);
        else if (strcmp(argv[i], "-i") == 0) prompt = argv[i + 1];
    }

    Transformer transformer;
    build_transformer(&transformer, checkpoint_path);
    if (steps <= 0 || steps > transformer.config.seq_len) {
        steps = transformer.config.seq_len;
    }

    int num_prompt_tokens = (int)strlen(prompt);
    int next = 1; /* BOS = 1 */
    int token = 1;
    int pos = 0;

    while (pos < steps) {
        float *logits = forward(&transformer, token, pos);
        if (pos < num_prompt_tokens) {
            next = (unsigned char)prompt[pos];
        } else {
            next = sample_argmax(logits, transformer.config.vocab_size);
        }
        pos++;
        if (next == 2 || next == 0) break; /* EOS = 2 */
        if (next >= 32 && next <= 126) {
            putchar(next);
        } else if (next == '\n') {
            putchar('\n');
        }
        token = next;
    }
    printf("\n[legacy_llama2_done layers=%d dim=%d hidden=%d steps=%d top_logit=%.4f]\n",
           transformer.config.n_layers,
           transformer.config.dim,
           transformer.config.hidden_dim,
           pos,
           (double)transformer.state.logits[token]);

    free_transformer(&transformer);
    return 0;
}
