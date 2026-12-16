## Design

Trail samples follow the producer segment in world coordinates; teleports do not create
streaks. Ring samples use a bounded angular count. Both raise cell coverage without
unbounded accumulation or additional buffers. The sample passes the same field through
regular per-frame drift, decay and vertex coverage; no new shader or physics state.
