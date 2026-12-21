# Requests to UNA

Three things UNA Transit cannot do with the current SDK and UNA app. Each one already has a
thread on the [developer forum](https://dev.unawatch.com/), so these are drafted as replies
that add our use case. The maintainer posts them; this page records what was asked.

## 1. Select button in a glance

Reply to [Feature Request - Select-button actions for community Glances](https://dev.unawatch.com/t/feature-request-select-button-actions-for-community-glances/53).
Roadmap milestone 4.

> +1 from UNA Transit, a glance that tells you when to leave for your next bus or tram
> (open source: https://github.com/lolly76/una-transit).
>
> It keeps one timetable for the way out and one for the way back and switches at a time
> of day the rider sets. A press on Select would let the rider flip the direction when the
> clock guesses wrong: a day off, a late shift, an evening out. Today the only way is the
> settings page in the phone app.
>
> What would cover it for us: the glance's service gets a "select pressed" event while the
> glance is on screen, and can redraw in response. Opening a full-screen view of the same
> app would be a bonus (all of today's departures), but the event alone is enough.

## 2. Files from the phone to a watch app

Reply to [Feature ideas: letting watch apps share data and receive files](https://dev.unawatch.com/t/feature-ideas-letting-watch-apps-share-data-and-receive-files/119),
which also links [additional phone app options to update app configs](https://dev.unawatch.com/t/feature-request-additional-phone-app-options-to-update-app-configs/80).
Roadmap milestones 3 and 5.

> UNA Transit would use both halves of this.
>
> **Sending a file to an app.** The glance reads a timetable file (a compact JSON of a few
> kilobytes) that the rider makes on a computer from their operator's open GTFS data.
> Today it goes over USB. Sharing it to the UNA app and having it land in the app's folder
> would make setup possible without a cable, and a renewal every couple of months painless.
> A shared incoming folder that apps look into, as suggested earlier in the thread, works
> for us: we would look for `timetable.json` and `timetable-return.json`.
>
> **A source the UNA app fetches on sync.** For live departures the watch needs a small
> file (under 1 KB) refreshed every minute or so while the rider is on the way. If a watch
> app could declare a URL in its manifest that the UNA app fetches and writes to the app's
> folder when it syncs, apps like ours would not need their own phone app. Data age is
> already handled: the file carries its own timestamp and the glance flags old data.

## 3. Choosing a stop in the phone app

Same thread as request 2, or a new one if UNA prefers.
Roadmap milestones 2 and 3.

> A related settings idea: let a config field offer choices read from a file in the app's
> folder on the watch. UNA Transit's timetable tool could write every stop of a line to the
> watch; with a field of type "choice from file", the rider could then pick their stop and
> direction in the UNA app instead of on a computer. A static list in the manifest cannot
> do this, because the stops depend on the rider's network.
