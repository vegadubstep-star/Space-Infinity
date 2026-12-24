# Rejected rate-varying packet
After native coverage failure in 51665770575, benchmark every packet call
forcing a rebuild, with pitch now continuously moving by a bounded synthetic
0.01% sinusoidal drift in every case. Both sides receive the identical rate,
same exact 16 taps, amount, original phase and ordered mid/side summation.
Not the actual processor or reproduction of any exact signature drift path.
GCC C++17 -O3 -mavx2 -ffp-contract=off; 300,000 full-stack comparisons exact.
24 configurations, six mirrored pairs each, 48 stacks x 2400 frames. Only
4/24 median gains, min -4.84%, median -1.04%, max +2.45% for the forced
rebuild route. Reject packet for this experiment. Do not turn off calibrated
wander to improve the hit rate or bypass the native coverage failure.
