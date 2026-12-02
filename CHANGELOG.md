# Changelog

## 0.2.0 — 2 Dec 2026: Diptych Kerf (was Unofficial Blades)

Look and name only; the sound code is unchanged.

* Renamed **Diptych Kerf**. The plug-in codes (aufx / UBld / Ptdt) and the bundle identity are unchanged, so old projects find it under the new name.
  The installer removes the old `Unofficial Blades.component`; the old `.vst3` has to be deleted by hand. If Logic keeps showing the old name:
  Plug-in Manager > Reset & Rescan Selection, then restart.
* New panel in the gold "sections" look of Anamnesis 0.3.1 (868 x 639): Sidechain FM, Filter 1, Filter 2, Gain, Link, Topology, Routing, Notes; flow lines for
  FM 1, FM 2 and Offset; a Zoom menu (75% to 200%, saved with the project; older projects open at 100%).
* The knobs have no typing boxes any more (drag, double-click resets, Shift for fine moves).
* The 18 controls are exactly the 0.1.0 list (checked against the list and a project written by the 0.1.0 code).
* New check program BladesCheck (272 checks, Linux CI job) and panel pictures on the `panel-pictures` branch; the old one-picture tool and workflow are gone.
* Fonts built in: Space Grotesk and Marcellus (SIL OFL, licences in `Fonts/` and in the zip).
* GitHub Actions run 46987477082 (b6417d3): green. **Tested by the owner in Logic on the Intel Mac, 2 Dec 2026: "works, looks and sounds good, no problems"**
  (one overall answer; Mac not named in the reply; M4 not reported; old project loading not reported separately).

## 0.1.0 — 14 Oct 2026

First build: circuit model of the Blades dual multimode filter from the published schematic, 420 model tests, AU and VST3. First install in Logic 14 Oct;
routing buttons, FM, Drive, Topology and Link confirmed on both Macs 29 Nov.
