"""Illustrate the audited UI laws (not competitor measurements)."""
import os
os.environ.setdefault('MPLCONFIGDIR', '/tmp/infinity-matplotlib')
os.environ.setdefault('XDG_CACHE_HOME', '/tmp/infinity-chart-cache')
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from pathlib import Path
x = np.linspace(0, 1, 301)
fig, axs = plt.subplots(2, 3, figsize=(12, 6.4), layout='constrained')
fig.suptitle('Infinity control travel — musical values across the turn', fontsize=15)
curves = [
    ('Filter cutoff', 80 * 200**x, 'Hz'),
    ('Unison detune', 100 * x**2.5, '% of depth'),
    ('Main amp time', 1000 * x**4, 'ms'),
    ('Glide', 500 * x**5, 'ms'),
    ('Input drive / resonance', 100 * x**2, '% of range'),
    ('Master output', 20 * np.log10(np.maximum(1.2 * x*x, 1e-6)), 'dB'),
]
for ax, (name, y, unit) in zip(axs.flat, curves):
    ax.plot(x * 100, y, c='#1288af', lw=2.2)
    ax.set(title=name, xlabel='Knob travel (%)', ylabel=unit, xlim=(0, 100))
    ax.grid(alpha=.18)
    ax.spines[['top', 'right']].set_visible(False)
    if name == 'Filter cutoff':
        ax.set_yscale('log')
        ax.set_yticks([80, 200, 500, 1000, 2000, 5000, 16000])
        ax.set_yticklabels(['80', '200', '500', '1k', '2k', '5k', '16k'])
    if name == 'Master output':
        ax.set_ylim(-60, 1.7)
        ax.axhline(0, c='#888', lw=.5)
fig.savefig(Path(__file__).resolve().parents[2] / 'docs/control-response/RESPONSE_CURVES.png', dpi=150)
plt.close(fig)
