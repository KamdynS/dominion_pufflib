"""Fast training-loop diagnostics: a few epochs, printing what the dashboard hides.

Usage (from third_party/PufferLib): python ../../scripts/diag.py [epochs] [--env.opponent 1 ...]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import puffer  # noqa: F401  (installs MaskedPolicy)
import torch
from pufferlib import pufferl
from pufferlib.torch_pufferl import PuffeRL

epochs = int(sys.argv.pop(1)) if len(sys.argv) > 1 and sys.argv[1].isdigit() else 10
sys.argv = [sys.argv[0], *sys.argv[1:], "--slowly"]
args = pufferl.load_config("dominion")
args["train"].setdefault("total_timesteps", 10**9)
p = PuffeRL.create_pufferl(args) if hasattr(PuffeRL, "create_pufferl") else None
p.verbose = False

for ep in range(epochs):
    before = [x.detach().clone() for x in p.policy.parameters()]
    p.rollouts()
    # Inspect the rollout itself
    obs = p.observations  # (T, N, obs)
    mask = obs[..., -puffer.NUM_ACTIONS:]
    acts = p.actions[..., 0].long()
    legal_taken = mask.gather(-1, acts.unsqueeze(-1)).squeeze(-1)
    p.train()
    delta = sum((a - b).norm() ** 2 for a, b in zip(p.policy.parameters(), before)) ** 0.5
    L = p.losses
    E = getattr(p, "env_logs", {}) or {}
    print(f"ep {ep:3d} |dθ|={delta:.4f} lr={p.optimizer.param_groups[0]['lr']:.4g} "
          f"pg={L['policy_loss']:+.4f} v={L['value_loss']:.4f} ent={L['entropy']:.3f} "
          f"kl={L['approx_kl']:.2e} ev={L['explained_variance']:+.2f} | "
          f"rew nz={int((p.rewards != 0).sum())} mean_r={p.rewards[p.rewards != 0].mean().item() if (p.rewards != 0).any() else 0:+.3f} "
          f"legal_taken={legal_taken.float().mean():.3f} | "
          f"win={E.get('win', float('nan')):.3f} len={E.get('episode_length', float('nan')):.0f} "
          f"vp={E.get('vp', float('nan')):.1f} coins={E.get('max_coins_turn', float('nan')):.1f} "
          f"prov={E.get('provinces', float('nan')):.2f}")
