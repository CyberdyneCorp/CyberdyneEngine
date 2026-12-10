# Prove the viewport's slot reservation over every interleaving, not one scheduler's

## Why

`announce::tests::the_two_flags_never_let_both_sides_proceed_on_one_slot` failed in nightly
48237702211 (main at daf2ec4f) and in the `editor linux` job of #171 (job 148332530277), both at
`announce.rs:420` (#170).

The assertion at that line was `wrote > 0 && claimed_without_seeing_a_write > 0`: each side once
proceeded without seeing the other's flag. That is a statement about thread scheduling. If the
editor thread is preempted between raising its claim and lowering it, the runtime's whole loop sees
the claim on every iteration and `wrote` stays zero. A loaded four-core hosted runner makes that
likely.

The test also never checked the property it is named for. It counted how often each side
proceeded, and nothing compared the two sides. It re-implemented both sides inline too, with a
predicate the runtime does not use (`held_unpack(..).1 != slot`, which treats "no claim" as a claim
on slot 0). Dropping either side's second look from the publisher or the session, or relaxing the
flags from `SeqCst` to release/acquire, left it green.

## What changes

- `AnnouncementPage::runtime_may_write` and `AnnouncementPage::editor_may_read`: each side's second
  look, the decision of the two-flag reservation. The publisher's `reserve` and the session's
  `claim` call them, and so do the tests. The protocol and the code it runs are not changed.
- `the_two_flags_never_let_both_sides_proceed_on_one_slot` now runs every interleaving of the two
  sides' steps on the real page: raise the flag, take the second look, leave. That is 20 schedules,
  each over two mappings of one `memfd`. The runtime and the editor are never inside one slot at
  once. In the two sequential schedules both sides proceed, which replaces the old liveness assert.
  On different slots, every schedule lets both proceed.
- `the_two_flags_hold_between_two_threads_started_together`: the same property between two real
  threads over 20,000 rounds. A spin barrier starts each round. Each side keeps its flag raised
  until both have looked, so two sides that both proceeded were inside at once. This case tests the
  memory orderings, which a single-threaded schedule cannot. It assumes nothing about scheduling,
  so a correct protocol cannot fail it.

No protocol bug was found. The two-flag protocol holds under every schedule, and the threaded case
found no violation in 600 runs (`evidence/mutations.txt`).

## Impact

- `editor-viewport-and-gizmos`: a new requirement. The shared-texture slot reservation is exclusive,
  and its test proves that over every interleaving and catches a relaxed ordering.
- `editor/crates/cy-editor-viewport-transport` (`announce.rs`, `publisher.rs`, `session.rs`).
- macOS (`darwin.rs`) has its own page type with the same protocol, and it is unchanged here.
