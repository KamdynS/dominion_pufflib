"""`puffer` CLI with action masking for the PyTorch (CPU) backend.

PufferLib 4.0's CUDA trainer applies MY_ACTION_MASK natively; its PyTorch
trainer does not. Our observation ends with the legal-action mask, so we wrap
the policy to set illegal logits to -1e9 before sampling. Training recomputes
logits from stored observations, so rollouts and updates see the same mask.

Usage: python scripts/puffer.py train dominion [--train.total-timesteps N ...]
"""
import sys

import torch
import pufferlib.models as models

NUM_ACTIONS = 34  # every 2nd-edition base card (33) + pass; see dominion_env.h
_BasePolicy = models.Policy


def _mask(logits, obs_2d):
    legal = obs_2d[:, -NUM_ACTIONS:] > 0.5
    return logits.masked_fill(~legal, -1e9)


class MaskedPolicy(_BasePolicy):
    def forward_eval(self, x, state):
        logits, values, state = super().forward_eval(x, state)
        return _mask(logits, x), values, state

    def forward(self, x):
        logits, values = super().forward(x)
        return _mask(logits, x.reshape(-1, x.shape[-1])), values


models.Policy = MaskedPolicy

if __name__ == "__main__":
    from pufferlib import pufferl
    if "--slowly" not in sys.argv:
        sys.argv.append("--slowly")  # PyTorch backend (no CUDA on this machine)
    pufferl.main()
