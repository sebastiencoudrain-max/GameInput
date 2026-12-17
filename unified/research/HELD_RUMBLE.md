# Held rumble — specification for isolated research (not in RC3)

Status: proposal following the review at d0eefb3. No new INI key is read by
the RC3 DLL. Pulse mode remains the only production behavior, 250 ms by
default (1–1000 ms). Test on hardware before any later opt-in candidate.

## Proposed policy and invariants

- A nonzero game request accepted on an exact logical lease starts a bounded
  episode. Successful fresh **current** reading returned to the game for that
  lease may extend its liveness deadline (proposed 300 ms, 100–2000 ms).
  Unfiltered GetCurrentReading credits only the returned device. No credits
  for polling, callback delivery, failed calls, or historical/temporal queries:
  old observations cannot establish ongoing input use. A fresh current reading
  is evidence of use, not proof of physical identity or foreground focus.
- Cap the episode at 30 s by default (proposed 1–600 s). A change in strength
  or a repeated nonzero request while active does not restart this absolute
  deadline. Only a new explicit request after the previous episode has
  definitely stopped can begin another episode; credits alone cannot start
  or resurrect outputs. Proposed cap and liveness settings need independent
  validation, including a liveness interval longer than the cap.
- Zero/null motor request, deadline, cap, generation change, route changes
  and observed lease loss all stop/revoke the episode. Stop barriers take
  priority over starts across both Hybrid providers. On stop failure, keep
  retrying and refuse new starts until the stop is acknowledged; no renewal
  by credits during the barrier.
- Credits carry the full lease and monotonic observation/return time.
  Deduplicate/coalesce on the owner worker. Recheck at consumption: an expired
  or revoked episode cannot be extended by a late queued credit; stale queued
  starts retain the existing 100 ms drop rule. Process stop/expiry before
  credits and new starts. Saturating arithmetic for deadline calculations.
  No new callback thread and no backend call under the published-state lock.
- XInput output has no native duration: renewal changes only software expiry,
  not XInputSetState calls. SDL would require renewing finite hardware pulses
  before expiry, with bounded cadence and explicit handling of failed renewals.
  Do not assume both providers have identical timing.
- Focus loss is not currently observed by the facade; successful reads can
  continue in the background. Do not promise stop-on-focus-loss until an
  authoritative focus signal has been tested. Likewise a process kill,
  blocked owner or underlying slot replacement cannot guarantee physical
  stop, especially with XInput's durationless command.

## Gates before runtime integration

1. Portable model: deterministic clock, two leases and all deadline edges;
   filtered/unfiltered current read credit; historical read rejection; renewal
   caps unaffected by intensity changes; no late-credit resurrection;
   stop failure, generation and route change, bounded queue and delayed worker.
2. Synthetic adapter/SDK probes: actual read returns and owner processing,
   no additional XInput writes on credit, SDL finite renewals, output error
   recovery, no effects on another logical lease, both Hybrid priorities.
3. Physical comparison under Windows and Wine/Proton: baseline Pulse 250 and
   Pulse 1000, then explicit opt-in Held. One continuous request with active
   reads should stop by default at 30 s (not run for 60 s); a 60 s sustain test
   requires an explicit cap greater than 60 s. Test idle reads/menus,
   disconnect, hotplug, background and normal exit. Record game/build,
   provider, controller, measured output and observed deadline.
4. Only after these gates, decide whether to expose Held. Never silently
   migrate an existing Pulse configuration.
