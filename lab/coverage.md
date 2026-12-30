# Acceptance matrix for the Blood migration

This is the original phases 0–3 inventory. See [current preview evidence and outstanding checks](../VALIDATION.md). The target is the behavior at 5022ad5. This is the inventory for later work, not a claim that the prototype covers production. A scenario is complete only with evidence for the selected host.

| Workflow | Acceptance scenario | Current evidence or phase |
|---|---|---|
| Startup and ownership | Fail closed outside a marked profile, reject a second writer, reject schema >1, relaunch a valid profile | Lab engine and Windows runs |
| Data integrity | Reuse an op, reject stale rev, abort event insert, verify no partial rows, exchange DB in both directions | Lab engine tests, synthetic subset |
| Tasks | Create bilingual title, edit, complete, reopen, soft delete and reload | Lab engine and UI |
| Task details | Preserve notes, checklist, category, priority, board links, custom estimates, deadlines and archive on round trip | Phase 4 |
| Planning | Move visible neighbors in Today, widget and Calendar, preserve hidden order and independent Board ranking across dates | Phase 4, day-order tests as reference |
| Projects, goals and periods | Archive and restore linked records without losing references, filter by workspace | Phase 4 |
| Board and Inbox | Edit columns, move a card, triage Inbox, undo archive and preserve order after restart | Phase 4 |
| Calendar and capacity | Change one allocation, preserve other dates, navigate month and first weekday, compare weekly totals | Phase 4 |
| Routines | Generate at the tracking boundary, avoid duplicates after offline days, apply time off, restore and pause templates | Phase 4 |
| Timers | Start two stopwatches, pause and resume, settle on completion, recover uncertain timers | Lab partial, advanced controls in phase 4 |
| Countdown, Pomodoro, reports | Handle expiry, extension, breaks, correction, overlapping intervals and clipped daily totals | Phase 4 |
| Reviews | Catch up over drafts and missing days, skip day, preserve notes, reopen without undoing completed work | Phases 4 and 5 |
| Missed | Persist notDone, no draft effect on eligibility, submit enables future-only suggestions immediately, preserve original review and avoid duplicate allocations | Agreed change for phase 5 only |
| Unfinished and scheduling | Preserve prior overdue eligibility, exclude Skipped and routines, honor active timers, rest days and limits, reject stale batches, commit split moves atomically | Phases 4 and 5 |
| Trash | Restore before expiry, leave historical time intact, avoid resuming timers, purge safely after retention | Phase 4 |
| Main, widget and tray | Check both revisions, exit and reopen, switch click-through and unlock | Lab automated state checks, physical hit testing pending |
| Placement and appearance | Exercise 84 appearance combinations, collapse, dragging, independent filters, display removal and DPI change | Phase 7 |
| Notifications and startup | Test reminder window, snooze, dismiss, audio, sign-in and unrelated shortcuts on isolated machine | Phases 4 and 7 |
| CLI and assistant | Protocol 1 tasks and detail under active owner; compare agenda, capacity, preview and atomic offline writes later | Lab read subset, remainder phase 6 |
| Import and recovery | Validate v4 import and repeat, merge conflicts, restore backup into empty profile, compare revisions and sessions | Phase 6 |
| Sync | Use synthetic credentials to test convergence, wrong key, conflicts, rollback checkpoint and network loss | Phase 6 |
| Updates | Verify signed assets, reject wrong key, retain rollback binary and backup, keep A wrapper and engine in sync | Phase 6 |
| Stability | Restart after termination, check for orphan processes, inspect eight-hour series and memory slope | Phases 3 and 7 |
| Distribution | Clean Windows install, upgrade, rollback and trial report before any separate release decision | Phase 7 |
