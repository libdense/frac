#!/usr/bin/env python3
"""
train_tiny_weights.py — Train an authentic 4-layer Llama-2 fp32 Transformer
checkpoint (`frac/fixtures/frac_tiny_llm.bin`) in pure NumPy (analytical backprop
+ AdamW) for unmodified `legacy_llama2_c.c` execution inside Softspace cavities.

Architecture:
  dim=48, hidden_dim=128, n_layers=4, n_heads=4, n_kv_heads=4, vocab_size=256, seq_len=64
"""

import math
import os
import struct
import sys
import numpy as np


def silu(x):
    return x / (1.0 + np.exp(-np.clip(x, -20.0, 20.0)))


def dsilu(x):
    s = 1.0 / (1.0 + np.exp(-np.clip(x, -20.0, 20.0)))
    return s * (1.0 + x * (1.0 - s))


def rmsnorm_fwd(x, w):
    ms = np.mean(x * x, axis=-1, keepdims=True)
    inv = 1.0 / np.sqrt(ms + 1e-5)
    return x * inv * w, inv


def rmsnorm_bwd(dout, x, w, inv):
    d = x.shape[-1]
    dw = np.sum(dout * x * inv, axis=0)
    dx_hat = dout * w
    dx = inv * (dx_hat - x * (inv * inv / d) * np.sum(dx_hat * x, axis=-1, keepdims=True))
    return dx, dw


def precompute_rope(seq_len, head_size):
    pos = np.arange(seq_len, dtype=np.float32)[:, None]
    idx = np.arange(0, head_size, 2, dtype=np.float32)[None, :]
    freqs = 1.0 / (10000.0 ** (idx / float(head_size)))
    angles = pos * freqs
    return np.cos(angles).astype(np.float32), np.sin(angles).astype(np.float32)


def apply_rope(vec, fcr, fci):
    # vec: (T, H, hs)
    v0 = vec[:, :, 0::2]
    v1 = vec[:, :, 1::2]
    out = np.empty_like(vec)
    out[:, :, 0::2] = v0 * fcr[:, None, :] - v1 * fci[:, None, :]
    out[:, :, 1::2] = v0 * fci[:, None, :] + v1 * fcr[:, None, :]
    return out


def apply_rope_bwd(dvec, fcr, fci):
    dv0 = dvec[:, :, 0::2]
    dv1 = dvec[:, :, 1::2]
    out = np.empty_like(dvec)
    out[:, :, 0::2] = dv0 * fcr[:, None, :] + dv1 * fci[:, None, :]
    out[:, :, 1::2] = -dv0 * fci[:, None, :] + dv1 * fcr[:, None, :]
    return out


def train_and_export(out_path: str):
    rng = np.random.default_rng(20261205)
    dim = 32
    hidden_dim = 84
    n_layers = 4
    n_heads = 4
    n_kv_heads = 4
    vocab_size = 256
    seq_len = 64
    head_size = dim // n_heads

    text = "Softspace runs Linux natively on Omarchy with zero interior erasure."
    tokens = np.array([1] + [ord(c) for c in text[: seq_len - 2]] + [2], dtype=np.int32)
    T = len(tokens) - 1
    x_tok = tokens[:-1]
    y_tok = tokens[1:]

    fcr, fci = precompute_rope(T, head_size)
    causal_mask = np.triu(np.full((T, T), -1e9, dtype=np.float32), k=1)

    scale = 0.08
    params = {
        "tok_emb": rng.normal(0.0, scale, (vocab_size, dim)).astype(np.float32),
        "rms_final": np.ones((dim,), dtype=np.float32),
    }
    for l in range(n_layers):
        params[f"rms_att_{l}"] = np.ones((dim,), dtype=np.float32)
        params[f"wq_{l}"] = rng.normal(0.0, scale, (dim, dim)).astype(np.float32)
        params[f"wk_{l}"] = rng.normal(0.0, scale, (dim, dim)).astype(np.float32)
        params[f"wv_{l}"] = rng.normal(0.0, scale, (dim, dim)).astype(np.float32)
        params[f"wo_{l}"] = rng.normal(0.0, scale * 0.5, (dim, dim)).astype(np.float32)
        params[f"rms_ffn_{l}"] = np.ones((dim,), dtype=np.float32)
        params[f"w1_{l}"] = rng.normal(0.0, scale, (hidden_dim, dim)).astype(np.float32)
        params[f"w2_{l}"] = rng.normal(0.0, scale * 0.5, (dim, hidden_dim)).astype(np.float32)
        params[f"w3_{l}"] = rng.normal(0.0, scale, (hidden_dim, dim)).astype(np.float32)

    m_adam = {k: np.zeros_like(v) for k, v in params.items()}
    v_adam = {k: np.zeros_like(v) for k, v in params.items()}
    lr = 0.012
    b1, b2, eps = 0.9, 0.98, 1e-8

    for step in range(1, 221):
        # Forward pass (note: llama2.c matmul computes x @ W.T because W is (out_dim, in_dim))
        x = params["tok_emb"][x_tok].copy()  # (T, dim)
        cache = []

        for l in range(n_layers):
            xb, inv_att = rmsnorm_fwd(x, params[f"rms_att_{l}"])
            q = xb @ params[f"wq_{l}"].T
            k = xb @ params[f"wk_{l}"].T
            v = xb @ params[f"wv_{l}"].T

            qh = apply_rope(q.reshape(T, n_heads, head_size), fcr, fci)
            kh = apply_rope(k.reshape(T, n_heads, head_size), fcr, fci)
            vh = v.reshape(T, n_heads, head_size)

            # (n_heads, T, T)
            scores = np.einsum("thd,shd->hts", qh, kh) / math.sqrt(head_size)
            scores = scores + causal_mask[None, :, :]
            scores_max = np.max(scores, axis=-1, keepdims=True)
            exp_s = np.exp(scores - scores_max)
            att = exp_s / np.sum(exp_s, axis=-1, keepdims=True)

            att_out_h = np.einsum("hts,shd->thd", att, vh)
            att_out = att_out_h.reshape(T, dim)
            x_mid = x + att_out @ params[f"wo_{l}"].T

            xb_ffn, inv_ffn = rmsnorm_fwd(x_mid, params[f"rms_ffn_{l}"])
            h1 = xb_ffn @ params[f"w1_{l}"].T
            h3 = xb_ffn @ params[f"w3_{l}"].T
            silu_h1 = silu(h1)
            hb = silu_h1 * h3
            x_next = x_mid + hb @ params[f"w2_{l}"].T

            cache.append((x, xb, inv_att, qh, kh, vh, att, att_out, x_mid, xb_ffn, inv_ffn, h1, h3, silu_h1, hb))
            x = x_next

        x_fin, inv_fin = rmsnorm_fwd(x, params["rms_final"])
        logits = x_fin @ params["tok_emb"].T  # shared classifier weights
        lmax = np.max(logits, axis=-1, keepdims=True)
        exp_l = np.exp(logits - lmax)
        probs = exp_l / np.sum(exp_l, axis=-1, keepdims=True)

        loss = -float(np.mean(np.log(probs[np.arange(T), y_tok] + 1e-12)))
        if loss < 0.002 and step >= 80:
            break

        # Backward pass
        grads = {k: np.zeros_like(v) for k, v in params.items()}
        dlogits = probs.copy()
        dlogits[np.arange(T), y_tok] -= 1.0
        dlogits /= float(T)

        grads["tok_emb"] += dlogits.T @ x_fin
        dx_fin = dlogits @ params["tok_emb"]
        dx, grads["rms_final"] = rmsnorm_bwd(dx_fin, x, params["rms_final"], inv_fin)

        for l in reversed(range(n_layers)):
            x_in, xb, inv_att, qh, kh, vh, att, att_out, x_mid, xb_ffn, inv_ffn, h1, h3, silu_h1, hb = cache[l]

            grads[f"w2_{l}"] = dx.T @ hb
            dhb = dx @ params[f"w2_{l}"]
            dh3 = dhb * silu_h1
            dh1 = dhb * h3 * dsilu(h1)
            grads[f"w1_{l}"] = dh1.T @ xb_ffn
            grads[f"w3_{l}"] = dh3.T @ xb_ffn
            dxb_ffn = dh1 @ params[f"w1_{l}"] + dh3 @ params[f"w3_{l}"]
            dx_ffn, grads[f"rms_ffn_{l}"] = rmsnorm_bwd(dxb_ffn, x_mid, params[f"rms_ffn_{l}"], inv_ffn)
            dx_mid = dx + dx_ffn

            grads[f"wo_{l}"] = dx_mid.T @ att_out
            datt_out = (dx_mid @ params[f"wo_{l}"]).reshape(T, n_heads, head_size)

            dvh = np.einsum("hts,thd->shd", att, datt_out)
            datt = np.einsum("thd,shd->hts", datt_out, vh)
            dscores = att * (datt - np.sum(datt * att, axis=-1, keepdims=True)) / math.sqrt(head_size)

            dqh = np.einsum("hts,shd->thd", dscores, kh)
            dkh = np.einsum("hts,thd->shd", dscores, qh)

            dq = apply_rope_bwd(dqh, fcr, fci).reshape(T, dim)
            dk = apply_rope_bwd(dkh, fcr, fci).reshape(T, dim)
            dv = dvh.reshape(T, dim)

            grads[f"wq_{l}"] = dq.T @ xb
            grads[f"wk_{l}"] = dk.T @ xb
            grads[f"wv_{l}"] = dv.T @ xb
            dxb = dq @ params[f"wq_{l}"] + dk @ params[f"wk_{l}"] + dv @ params[f"wv_{l}"]
            dx_att, grads[f"rms_att_{l}"] = rmsnorm_bwd(dxb, x_in, params[f"rms_att_{l}"], inv_att)
            dx = dx_mid + dx_att

        np.add.at(grads["tok_emb"], x_tok, dx)

        for k in params:
            g = np.clip(grads[k], -1.0, 1.0)
            m_adam[k] = b1 * m_adam[k] + (1.0 - b1) * g
            v_adam[k] = b2 * v_adam[k] + (1.0 - b2) * (g * g)
            mh = m_adam[k] / (1.0 - b1 ** step)
            vh_corr = v_adam[k] / (1.0 - b2 ** step)
            params[k] -= lr * mh / (np.sqrt(vh_corr) + eps)

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "wb") as f:
        # Positive vocab_size signals shared token_embedding_table == wcls in llama2.c
        f.write(struct.pack("<7i", dim, hidden_dim, n_layers, n_heads, n_kv_heads, vocab_size, seq_len))
        f.write(params["tok_emb"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"rms_att_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"wq_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"wk_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"wv_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"wo_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"rms_ffn_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"w1_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"w2_{l}"].astype("<f4").tobytes())
        for l in range(n_layers):
            f.write(params[f"w3_{l}"].astype("<f4").tobytes())
        f.write(params["rms_final"].astype("<f4").tobytes())

    print(f"[train_tiny_weights] Exported {out_path} ({os.path.getsize(out_path)} bytes, final_loss={loss:.6f})")


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "frac/fixtures/frac_tiny_llm.bin"
    train_and_export(out)
