# AUDYO MACHINE reference chains

The commercial names below identify listening targets. The rack's modules are independent implementations. Matching a control name or general effect does not establish a sound match.

## Vocal bus and lead

| Reference | Closest rack module | Remaining difference |
| --- | --- | --- |
| L1 | Output | Lookahead peak limiting with threshold, ceiling and release. Gain mapping was checked against L1. Full transient and release matching remains open. |
| NS1 | Gate | A gate can reduce quiet passages. Adaptive broadband noise suppression is still missing. |
| Vocal Rider | Rider | RMS-based gain riding with an optional music sidechain. Reference response matching remains open. |
| R-Vox | Comp and Gate | General compression and gating. No R-Vox transfer model. |
| Auto-Tune | None | Pitch detection, scale selection and pitch correction are still missing. |
| Pro-Q 4 | EQ | Six-band EQ. Dynamic EQ, spectral processing and the full Pro-Q feature set are missing. |
| CLA-76 | Comp | General compressor. Ratio and attack functions were inspected with REA and level curves were measured. FET behavior is not yet modeled. |
| Abbey Road RS56 | EQ | General EQ. The passive filter curves and stepped controls are not modeled. |
| DeEsser and Sibilance | De-Esser | General sibilance reduction. Separate reference models are missing. |
| Silk Vocal | Resonance | Multiband resonance reduction. The reference algorithm has not been matched. |
| J37 | Tape Drive | Tape-style saturation. J37 transport and tape behavior have not been matched. |
| Hard compression | Comp | Set a high ratio and fast attack to start. |
| Chorus | Movement | Modulated voices with mix and rate controls. |
| Delay and Reverb | Space | Combined spatial effects. Separate instances inside one rack are not available. |

## Backup vocals

| Reference | Closest rack module | Remaining difference |
| --- | --- | --- |
| Vocal Rider | Rider | Reference response matching remains open. |
| R-Vox | Comp and Gate | No R-Vox transfer model. |
| DeEsser | De-Esser | General sibilance reduction. |
| Pro-Q 4 | EQ | Six-band EQ without the full Pro-Q feature set. |
| VocalCentric | Voice | Compression, tone, doubling and reverb macro. Reference matching remains open. |
| Trackspacer | Spacer | Sidechain-driven 16-band attenuation. Reference response matching remains open. |

## Master and effects

| Reference | Closest rack module | Remaining difference |
| --- | --- | --- |
| Kramer Tape | Tape Drive | No dedicated Kramer Tape model. |
| PuigTec MEQ5 | EQ | No dedicated passive midrange curves or stepped controls. |
| C6 | Multiband | Four-band compression. C6's additional bands and controls are missing. |
| L1 | Output | Threshold-to-ceiling gain mapping checked against L1. |
| The God Particle | None | No dedicated mastering model. |
| WLM | Loudness metering | Verify meter behavior against the reference before relying on a matching reading. |
| Valhalla VintageVerb | Space | General reverb. Reference algorithms and modulation are missing. |
| H-Delay | Space | General delay. Reference filtering, modulation and nonlinear behavior have not been matched. |

Use separate rack instances for separate vocal, backup and master buses, and when a module is needed more than once. The initial factory preset contains only the Tone filter.

## Reference work

An offline Audio Unit probe was used with the installed Waves effects. L1 at a threshold of -12 dB and ceiling of -3 dB raised a -30 dB sine to approximately -21 dB and limited louder steady tones near -3 dB. The rack's output gain mapping was updated accordingly. Filter cutoff measurements were also taken with Waves F6 as a slope reference. The rack's 12, 24 and 36 dB/octave filters now use Butterworth section coefficients.

REA with Ghidra 12.2 analyzed the installed x86_64 CLA-76 DSP binary, including ratio and attack/release functions. Offline CLA-76 steady-tone measurements at fixed input and output settings showed distinct transfer curves for its ratio settings. Those curves remain reference data and are not implemented as a dedicated CLA-76 mode.

The reference checks cover limited settings and steady signals. Further work should compare transients, frequency response, distortion, stereo behavior and real vocal material at matched loudness. The rack unit tests cover the revised filter and limiter behavior.
