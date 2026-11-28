# Fixed-length Updates and one draw each Frame

The Game's logic runs in Updates of a fixed length (`update_hz`, default 60),
and the Game draws once each Frame with the interpolation factor from
`ox_alpha()`. ox gives no variable frame delta. Fixed-length Updates make the
Game's logic deterministic and let tests step it exactly. The cost is that the
Game must interpolate in `draw`, or accept judder when the display rate is not
a multiple of `update_hz`.

## Consequences

- ox limits one Frame to 0.25 s. After a long stop, the Game slows down. It
  does not run a burst of Updates.
- For real time, the Game uses ox's clock from the time slice (ADR 0013).
