"""Past-self pool for PufferLib's PyTorch (CPU) trainer.

PufferLib 4.0's self-play pool only exists in its CUDA trainer, so this adds a
simple version to the PyTorch one:

- Requires selfplay envs (env.opponent = 2): every env has 2 agent slots, env i
  owning slots 2i (seat 0) and 2i+1 (seat 1).
- In a fraction of envs ("pool envs"), seat 1 is played by a frozen snapshot of
  an older policy instead of the learner. Its moves are excluded from training
  (zero advantage -> never sampled by prioritized replay).
- Every `snap_every` epochs the current weights are added to the pool (max
  `size`, oldest evicted, first snapshot kept). Every `swap_every` epochs a new
  opponent is drawn from the pool, weighted toward recent snapshots.
- Tracks the learner's win rate against pool opponents.

Config via environment variables: POOL_FRAC (0 = off), POOL_SNAP_EVERY, POOL_SWAP_EVERY, POOL_SIZE.
"""
import copy
import os
import random

import torch

import pufferlib.torch_pufferl as tp
from pufferlib.torch_pufferl import PuffeRL, sample_logits, _actions_for_vec_step


class PoolPuffeRL(PuffeRL):
    def setup_pool(self, frac, snap_every=20, swap_every=4, size=12, seed=0):
        n_envs = self.total_agents // 2
        n_pool = int(frac * n_envs)
        self.opp_idx = torch.arange(n_pool) * 2 + 1          # seat-1 slots in pool envs
        self.pool_learner_idx = torch.arange(n_pool) * 2     # the learner's slots there
        self.pool, self.snap_every, self.swap_every, self.size = [], snap_every, swap_every, size
        self.rng = random.Random(seed)
        self.opp_policy = copy.deepcopy(self.policy).eval()
        for p in self.opp_policy.parameters():
            p.requires_grad_(False)
        self.pool_wins = self.pool_games = 0
        self.opp_id = 0
        self._snapshot()
        self._swap()
        # Exclude opponent rows from training: zero their advantages.
        orig = tp.compute_puff_advantage
        opp_idx = self.opp_idx

        def masked_advantage(*a, **k):
            adv = orig(*a, **k)
            adv[opp_idx] = 0
            return adv
        tp.compute_puff_advantage = masked_advantage

    def _snapshot(self):
        sd = {k: v.detach().clone() for k, v in self.policy.state_dict().items()}
        self.pool.append((self.epoch, sd))
        if len(self.pool) > self.size:
            del self.pool[1]  # keep the very first snapshot, evict the oldest of the rest

    def _swap(self):
        # Favor recent snapshots (weight ~ sqrt(rank)), like PufferLib's CUDA pool.
        w = [(i + 1) ** 0.5 for i in range(len(self.pool))]
        self.opp_id, sd = self.rng.choices(self.pool, weights=w)[0]
        self.opp_policy.load_state_dict(sd)

    def pool_step(self):
        """Call after each train(): snapshot / swap on schedule."""
        if self.epoch % self.snap_every == 0:
            self._snapshot()
        if self.epoch % self.swap_every == 0:
            self._swap()

    def pool_stats(self):
        w = self.pool_wins / max(1, self.pool_games)
        g = self.pool_games
        self.pool_wins = self.pool_games = 0
        return {"pool_win": w, "pool_games": g, "pool_size": len(self.pool), "pool_opp_epoch": self.opp_id}

    def rollouts(self):
        # Same as PuffeRL.rollouts, plus: seat-1 actions in pool envs come from the
        # frozen opponent, and pool-game outcomes are counted.
        prof = self.profile
        config = self.config
        device = self.device
        horizon = config['horizon']

        self.state = tuple(torch.zeros_like(s) for s in self.state) if self.state else ()
        o = self.vec_obs
        r = torch.zeros(self.total_agents, device=device)
        d = torch.zeros(self.total_agents, device=device)

        P = tp.Profile
        prof.mark(0)
        for t in range(horizon):
            o_device = torch.as_tensor(o, device=device)
            prof.mark(1)
            with torch.no_grad():
                logits, value, state = self.policy.forward_eval(o_device, self.state)
                action, logprob, _ = sample_logits(logits)
                if len(self.opp_idx):
                    ol, _, _ = self.opp_policy.forward_eval(o_device[self.opp_idx], ())
                    oa, _, _ = sample_logits(ol)
                    action[self.opp_idx] = oa
            prof.mark(2)
            with torch.no_grad():
                self.state = state
                self.observations[t] = o_device
                self.actions[t] = action
                self.logprobs[t] = logprob
                self.rewards[t] = torch.as_tensor(r, device=device)
                self.terminals[t] = torch.as_tensor(d, device=device).float()
                self.values[t] = value.flatten()
            prof.mark(2)
            self._vec.cpu_step(_actions_for_vec_step(action).data_ptr())
            o, r, d = self.vec_obs, self.vec_rewards, self.vec_terminals
            if len(self.pool_learner_idx):
                done = d[self.pool_learner_idx] > 0
                self.pool_games += int(done.sum())
                self.pool_wins += int((done & (r[self.pool_learner_idx] > 0)).sum())
            prof.mark(3)
            prof.elapsed(P.EVAL_GPU, 1, 2)
            prof.elapsed(P.EVAL_ENV, 2, 3)

        prof.mark(1)
        prof.elapsed(P.ROLLOUT, 0, 1)
        self.global_step += self.total_agents * horizon
        self.env_logs = self._vec.log()


def from_env():
    frac = float(os.environ.get("POOL_FRAC", "0"))
    return frac, dict(snap_every=int(os.environ.get("POOL_SNAP_EVERY", "20")),
                      swap_every=int(os.environ.get("POOL_SWAP_EVERY", "4")),
                      size=int(os.environ.get("POOL_SIZE", "12")))
