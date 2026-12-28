# Tasks

- [x] 1. Measure what idle workers cost in an optimised build (`evidence/idle-workers.txt`)
- [x] 2. Look through the queues only when a task is ready; sleep until woken
- [x] 3. Order the submission's count and the worker's, and notify after the idle lock, so that no wake is missed; show the miss without it
- [x] 4. Regression tests: idle workers look at nobody's queues, and a task wakes a sleeping worker; both seen failing with the fault put back
- [x] 5. The jobs suites under ThreadSanitizer, and `just test-bench-jobs` against its recorded thresholds
