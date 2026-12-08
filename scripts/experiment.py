"""Run one training experiment and save its history + final model.

Env vars: SAVE_EVERY=N (snapshot every N epochs), POOL_FRAC=0.5 (past-self pool; see pool.py).

Usage (from third_party/PufferLib):
  python ../../scripts/experiment.py NAME [--train.total-timesteps N] [--env.shape-actions 0.05 ...]
Writes results/NAME.json and results/NAME.pt at the repo root.
"""
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import puffer  # noqa: F401  (installs MaskedPolicy)
import torch
from pufferlib import pufferl
from pufferlib.torch_pufferl import PuffeRL

name = sys.argv.pop(1)
overrides = sys.argv[1:]
sys.argv = [sys.argv[0], *overrides, "--slowly"]
args = pufferl.load_config("dominion")

out_dir = os.path.join(HERE, "..", "results")
os.makedirs(out_dir, exist_ok=True)

import pool as poolmod  # noqa: E402
pool_frac, pool_kw = poolmod.from_env()
if pool_frac > 0:
    # Anchor (BM) envs may overlap pool envs: their seat 1 is a PASS-only dummy, so the frozen
    # opponent's action is ignored there (pool_win then also counts some games vs BM).
    assert args["env"]["opponent"] == 2, "pool needs selfplay envs"
    p = poolmod.PoolPuffeRL.create_pufferl(args)
    p.setup_pool(pool_frac, **pool_kw)
else:
    p = PuffeRL.create_pufferl(args)
p.verbose = False
history, t0 = [], time.time()
while p.global_step < args["train"]["total_timesteps"]:
    p.rollouts()
    p.train()
    env = {k: float(v) for k, v in (getattr(p, "env_logs", {}) or {}).items()}
    if pool_frac > 0:
        p.pool_step()
        env.update(p.pool_stats())
    if env:
        env["step"] = p.global_step
        history.append(env)
    save_every = int(os.environ.get("SAVE_EVERY", "0"))  # epochs; 0 = final only
    if save_every and p.epoch % save_every == 0:
        os.makedirs(os.path.join(out_dir, f"{name}_ckpt"), exist_ok=True)
        torch.save(p.policy.state_dict(),
                   os.path.join(out_dir, f"{name}_ckpt", f"{p.global_step // 1_000_000:05d}M.pt"))
    if p.epoch % 20 == 0 and env:
        print(f"[{name}] {p.global_step/1e6:6.1f}M  win={env.get('win', 0):.3f} vs_bm={env.get('win_vs_bm', 0):.3f} bm_frac={env.get('bm_frac', 0):.2f} "
              f"vp={env.get('vp', 0):.1f}-{env.get('opp_vp', 0):.1f} "
              f"act/turn={env.get('actions_per_turn', 0):.2f} len={env.get('episode_length', 0):.0f} "
              f"draw/turn={env.get('draw_per_turn', 0):.2f} prov={env.get('provinces', 0):.2f} "
              f"full={env.get('full_turns', 0):.2f} dblprov={env.get('dbl_prov', 0):.2f}"
              + (f" pool_win={env['pool_win']:.3f} pool={env['pool_size']:.0f}" if pool_frac > 0 else ""),
              flush=True)

# Final = average of the last 10% of logged epochs (smooths noise)
tail = history[-max(1, len(history) // 10):]
final = {k: sum(h[k] for h in tail) / len(tail) for k in tail[0]}
with open(os.path.join(out_dir, f"{name}.json"), "w") as f:
    json.dump({"name": name, "overrides": overrides, "minutes": (time.time() - t0) / 60,
               "final": final, "history": history}, f)
torch.save(p.policy.state_dict(), os.path.join(out_dir, f"{name}.pt"))
print(f"[{name}] done in {(time.time()-t0)/60:.1f} min")
