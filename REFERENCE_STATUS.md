# Audyo Rack reference mapping

The rack contains original processors and controls inspired by the references below. These are working approximations. They have not been verified as feature-for-feature or sound-identical replacements.

| Rack module | Reference |
| --- | --- |
| Filter | Existing filter, unchanged in intent |
| Movement | Ableton Chorus |
| Width | Waves S1 Imager |
| Underwater | Existing processor |
| Output | Waves L1 |
| Tape Drive | Waves Abbey Road J37 |
| Glue Compressor | Waves R-Vox |
| Pump | Kickstart |
| Lo-Fi Drift | Waves Kramer Tape |
| Auto Pan | Cableguys PanCake |
| Input | Existing processor |
| Parametric EQ | FabFilter Pro-Q 4 |
| Compressor | Waves CLA-76 |
| Gate | Waves NS1 |
| Transient | Waves Smack Attack |
| De-Esser | Waves Sibilance |
| Rider | Waves Vocal Rider |
| Spacer | Wavesfactory Trackspacer |
| Multiband | Waves C6 |
| Resonance | Waves Silk Vocal |
| Voice | Waves Voicentric |
| Delay | Waves H-Delay |
| Reverb | Valhalla VintageVerb |
| RS 56 | Waves Abbey Road RS56 |
| MEQ 5 | Waves PuigTec MEQ5 |
| Mix Bus | Waves CLA MixDown |
| Master Chain | The God Particle |
| Drum Butter | XLN Audio DB-30 Drum Butter |
| Loudness Meter | Waves WLM |
| Pitch Correction | Waves Tune Real-Time |

## Validation and limitations

The automated tests exercise parameter registration, signal processing, state recall, repeated instances, EQ filter shapes and dynamic EQ across different host block sizes. The EQ displays its static filter response at the host sample rate. Dynamic gain is not included in that curve. They do not establish a match to the reference plug-ins. The interface uses original rack artwork and shared controls. It does not reproduce each reference interface exactly.

The installed Audio Units exposed parameter metadata for reference. The attempted REA binary analysis did not complete because the host could not inspect the process table or enumerate the binary slices. The proprietary DSP algorithms and complete parameter behavior remain unverified.

The passive EQ curves, compressor timing, tape behavior, reverb algorithms, pitch correction, drum processing and limiter behavior are approximations. Pitch correction uses a granular delay and can add latency. WLM uses the rack's loudness measurement implementation and does not cover all reference measurement modes. DB-30 has a subset of the reference controls. Waves Tune here refers to the installed Real-Time registration, not the offline editing workflow.
