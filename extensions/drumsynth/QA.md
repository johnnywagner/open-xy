# Drum Synth device checks

Record the extension and SDK commits, package identifier, engine and page
numbers, OS version and the other machines and extensions present. Back up the device and projects
before an authorized installation. Use a duplicate project when checking
saved patches from an earlier build. Keep recordings and firmware private.

- [ ] Confirm Drum Synth appears once in the instrument picker and that stock
      Drumline still plays independently. Test with Drumline Page if installed.
- [ ] Confirm boot and instrument selection. Load Kick and Snare. Reopen an older
      project using the same layout. Check the five parameter slots and M2 values.
- [ ] Turn the model knob through all ten sounds. Press through a full rotation
      from resonator to kick and back. Check a held step's model lock, graphic,
      model-specific titles, modulation labels and the Shift overlay.
- [ ] Set random above zero, compare several hits in both pitch modes and
      reload the project. Confirm the amount and toggle persist independently.
- [ ] Check pitched hits at C3, C4 and C5 with random off. Listen for octave
      tracking, pitch bends and clean returns to the original note.
- [ ] Compare one-shot, free loop and sync. At 120 BPM check for steady
      sixteenths around 125 ms, then vary tempo and sweep length into key sync.
      Enable random, turn it back off and move attack and length together.
      Confirm timing follows the patch after voice reuse and track changes.
      Switch from free loop to sync mid-note. Check the shaker as well as kick.
      Release during a repeat and turn gate down during the fade. Listen for
      a jump in level or an extra hit.
- [ ] Check M2 glyphs, fading titles, gate indicator and filter view. Switch
      to stock Drumline, a normal synth and a track-envelope kit. Check each
      page and return to Drum Synth.
- [ ] Listen to short gated kicks, long ringing hits, dense chords, fast
      retriggers and voice stealing. Check for clicks, stuck notes, dropped
      starts and lingering signal after the quiet hold. Repeat at low volume.
- [ ] Use the exact committed revision with profiling and sweep enabled.
      Record at least one complete hardware capture, run `sdk.py profile report`
      and retain both `block_percent` and `peak_percent`. Repeat clipped
      captures. Report each workload separately and flag any above 3.5% per voice.
      Also exercise short sync loops and overlapping releases in a real project.
