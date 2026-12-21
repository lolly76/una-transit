# Timetable data and its licences

UNA Transit ships no timetable data. The watch app, the store package and this repository
contain only code, icons and made-up test data. Each rider downloads their operator's GTFS
feed and turns it into a timetable for their own line with `tools/make_timetable.py`, so the
operator's terms apply to the rider's copy, not to the app.

This page sums up the terms of the feeds used to check the project. It is not legal advice:
the licence text and the operator's page are what count.

## Feeds used to check the project

| Network | Publisher | Licence | Used for |
|---|---|---|---|
| LiA, Le Havre (bus and tram) | Réseau de transport en commun Le Havre Seine Métropole LiA, [dataset](https://transport.data.gouv.fr/datasets/reseau-de-transport-en-commun-lia-gtfs-siri) | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/), with the transport.data.gouv.fr special conditions | The departure-by-departure comparison, a bus line both ways and a tram line in the simulator |
| Twisto, Caen | Twisto, [dataset](https://transport.data.gouv.fr/datasets/caen-la-mer-reseau-twisto-gtfs-siri-3) | Not specified on the dataset (21 December 2026) | A second network with a differently packed zip, and a period that spans the March clock change |

Neither feed is committed here, and the comparisons were run on local copies.

## ODbL feeds on transport.data.gouv.fr

Most French networks publish under the ODbL with the
[special conditions of transport.data.gouv.fr](https://doc.transport.data.gouv.fr/le-point-d-acces-national/cadre-juridique/conditions-dutilisation-des-donnees/licence-odbl).
In short:

- **Credit the source.** Name the producer and the ODbL. Where a screen is too small, as
  on a watch glance, the credit can sit in a page the user finds easily: the store page,
  this repository, or the rider's own notes.
- **Share alike only for data of the same kind.** Re-sharing is required for a derived
  database of the same nature, granularity, time frame and area as the original, and it
  then goes on transport.data.gouv.fr in the original format. A timetable for one stop
  and direction is a small extract in another format. Keeping it on your own watch is
  personal use.
- **Before sharing a timetable file with others,** credit the producer and the ODbL in
  what you share, and if you corrected the schedules, share the corrections with the
  producer on transport.data.gouv.fr.

The store page credits the networks the screenshots and checks relied on, in this form:

> UNA Transit was checked against timetables published by LiA (Le Havre Seine Métropole)
> on transport.data.gouv.fr under the Open Database Licence (ODbL). Riders make their own
> timetable from their operator's open data.

## Feeds with no stated licence

When a dataset states no licence, as Twisto's did on 21 December 2026, ask the operator
before sharing anything made from it. Using it for yourself on your own watch is a
different matter from redistributing it, but the operator's answer is what settles it.

## Other operators

Before using another operator's feed, read the licence on its dataset page. Open data
outside France often uses CC BY 4.0, which asks only for credit, or a licence of the
operator's own, which may restrict reuse or ask for a key.

## Real-time data

Live predictions (milestone 5) would bring their own terms: SIRI and GTFS-RT feeds, or an
API such as Transit's, can set quotas, display rules or keys. Review them before any live
source is added.
