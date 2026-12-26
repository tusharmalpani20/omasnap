# Replaying folded history

At the root of each checkout, run the following commands with the same evidence directory and a separate build directory per revision. The base is `4dfc246`, the change is `4f3e642`. Choose a CPU available on the host. I used core 6 on an i5-12500H, Qt 6.12.1, GCC 16.2.1, glibc 2.44, CMake Unix Makefiles and a Release build.

```bash
evidence=/absolute/path/to/these/files
revision=before  # use after for the second checkout
taskset -c 6 bash "$evidence/run.sh" > "$revision.csv"
cp "$evidence/probe" "$evidence/probe-$revision"
# After both builds
taskset -c 6 bash "$evidence/paired.sh" > paired.csv
```

The probe links the unchanged project core from each revision. Only the standalone driver uses GCC's `-fno-access-control` to call the same commit and replay functions directly. This bypasses pointer input, repainting and event delivery. After draining the initial snapshot it disables autosnapshots. Each fresh Qt offscreen process uses a synthetic 960 × 540 image and private temporary storage. The count excludes setup operations.

- `move` moves one rectangle.
- `mask` moves that rectangle with a 160 × 80 pixelated mask elsewhere.
- `through` first removes rows [70, 80) across that mask.
- `outside` instead removes rows [130, 140), below the mask.
- `layers` adds distinct rectangles with no mask or cut.

Each case checks the layer count, the 100-step undo limit, reopened pixels, the undo boundary after 101 undo attempts, and the pixels after 100 redos. Masked cases also compare against the mask rendered before moving. Cut cases compare against removing the band directly from the masked render and check that deleting the mask and aging that deletion out of history releases the extra replay operations.

`base_replay_ops` counts only the extra replay vector outside the 100 undo entries. `log_bytes` measures the complete saved JSON, excluding the source PNG. `glibc_bytes` adds glibc `mallinfo2().uordblks` and `hblkhd` after warming up. It includes the fixture, editor and Qt allocations. This is an allocator estimate, including possible cached blocks. It cannot isolate log storage or measure peak RSS.

The timer samples only `replayLog()` with 20 warmups and 101 calls. It uses thread CPU time in microseconds and excludes JSON, file I/O, painting and export. The two full sweeps ran at different times and under different system loads. Use `paired.csv` for the timing comparison. It alternates the order of the two revisions over four runs of the same 100 and 2,000 move cases. Results depend on CPU frequency and load.

`barriers.cpp` compares each case against its own image from before folding. Two clipped masks keep the replay prefix active while one mask moves away and back. Separate cases switch layer IDs, patch a group, or put a crop or cut between moves. All five check the retained step count and compare pixels after folding, reopening, undo and redo.
