# Rack layout and reference research

## What the references establish

Slate describes VMR 3 as a modular rack with scalable UI and sidechain support. Its FAQ discusses the newer interface. The public pages reviewed do not specify a single authoritative rack height in logical pixels. A host window, the usable rack area, display scaling and zoom all affect measurements.

- [Slate Digital VMR 3](https://slatedigital.com/vmr-3/)
- [Slate Digital VMR 3 FAQ](https://support.slatedigital.com/hc/en-us/articles/360001084427-VMR-3-0-FAQs)
- [Slate's earlier slots and modules guide](https://support.slatedigital.com/hc/en-us/articles/211057298-Slots-and-Modules) describes the earlier rack's eight slots. This is historical behavior and does not set Audyo's limit.
- [Adding and removing modules](https://support.slatedigital.com/hc/en-us/articles/211057388-Adding-and-Removing-Modules) documents module management.
- [Using the modules](https://support.slatedigital.com/hc/en-us/articles/211730447-Using-the-Modules) explains how slot-based automation relates to modules.
- [MusicRadar's 2014 review](https://www.musicradar.com/reviews/tech/slate-digital-virtual-mix-rack-616256) reports four visible modules at 1280 × 800 and six at 1920 × 1200. These are display resolutions and visible counts, not measured rack heights.

## Audyo layout decisions

The rack uses the host editor's available height. Adding or removing modules changes horizontal occupancy without requesting a new window size. The editor starts at 1000 × 600 logical pixels and permits resizing within its configured bounds. Compact controls are arranged in two columns. A module's expanded controls remain available in its popout. These are Audyo design choices, not measured VMR dimensions.

An accurate comparison requires measuring an installed VMR instance at a known zoom in the same host. Record the host, plugin version and format, display scale, zoom, window bounds, and the top and bottom of the module face. Measure the face separately from the title bar and rack header. Divide screenshot pixels by the effective display scale to estimate logical units. Repeat at each zoom and with different module types. The historical review alone cannot establish these values.

For visual review, compare face height and width, control spacing, readable labels, rendered sharpness at 1× and 2×, clipping at minimum size, and drag behavior. Check that removing a module does not change the editor dimensions.

## Processing references

REA inspection covered installed CLA-76 parameter-related functions and L1 functions including SetARC and an all-pass phase coefficient routine. The saved reports are in the development workspace under work/rea-*.json. These observations help identify parameter behavior and coefficient calculations. They do not establish a complete audio algorithm or an audible match.

Audyo uses its own DSP and visual assets. Reliable sound matching still requires controlled reference renders, level and latency alignment, and measurements across input levels, frequencies, transients, sample rates and parameter settings. Validate each module independently before claiming equivalence. The live EQ spectrum currently reflects the rack output rather than a separate analyzer at each EQ's input.
