# cluster2c tether geometry reconciliation (run #496, 11-22)

Measured facts (all from warm Release builds in build-ux1-release/):

1. Battery run r1 @07:07 (_c2c_run_r1_truth.txt): exit 7; TP6 tether FAIL (0 px),
   TP6 ring FAIL (5/16, cluster2d lane), hollow-center OK, ghost-rule OK.

2. Steady-window state after 6.0s melody + probe pump:
   parked=110.00 trackedUi=97.99 displayCenter=97.99 gainDb=6.000 engagementUi=1.0
   -> ghost anchor (gxd,gyf)=(206.78,168.00); truth node anchor (nxd,nyf)=(192.75,168.00).

3. eqx-c2b-geom-probe (draws the SHIPPED primitive drawLine alpha 0.4 over the
   viewport token on a CLEAN image, then replays the battery detector):
   - EXPECTED battery geometry (207,168)->(474,154), dx=+267: hits=0/64, A=-0.076.
     The 1px alpha-0.4 tether is INVISIBLE to ghostInkAt(): composite over bg is
     (39,83,106) -> channel-ratio floor pr=0.557 < kViewportR-0.12=0.553... just
     below the per-channel gate on r (and A max-branch 0.30 fails: bg->bc ratios
     r/g/b = .169/.204/.275; measured ratios give max branch ~0.27). The calib
     evidence _c2b_tether_calib.txt already showed 0 hits at every alpha<=0.60 for
     drawLine-only (stacks of copies never exceeded +2). => the shipped tether
     primitive can NEVER satisfy >=8 hits with >=8 walk samples.
   - LIVE geometry dx=-14: battery positive-walk loop `for s=6; s<dx-6` iterates
     ZERO times -> n=0, 0 hits. A 14px segment cannot host the pinned walk
     (needs dx > 12 for even one sample; >=8 samples needs dx >= ~38).

4. ROOT CAUSE (paint-emission audit, EQDisplay.cpp ghost loop @734-785):
   nx = freqToX(displayCenter(i,bp)) and gx = freqToX(bp.freq) make the tether a
   tracked-vs-parked segment: in any steady window |dx| is small (14px here), so
   the battery walk degenerates regardless of pump ordering. The pump-hoist fixed
   state freshness but NOT geometry length/direction.

5. FIX CANDIDATE (paint-side only, SpectralEngine.h untouched): draw the tether
   as the vertical segment from the ghost ring up to the painted response curve:
     nx = gx (parked x), ny = dbToY(displayBandResponseDb(bp, bp.freq, fs, eng))
   - dy = 168 - 140.37 = +27.6 px -> walk s=6..21 step4 => exactly 5 samples... 
     NOTE: battery walk is horizontal (x = gxd+s). A vertical tether yields 0 hits.
     => geometry must be DIAGONAL/LONG: candidate ghost->(node x of TRUTH pitch at
     engine tap y)? See next probe.

6. Constraint matrix for >=8 battery hits with the pinned detector+walk:
   - |dx| >= ~38 px along positive walk direction (from ghost anchor),
   - ink must clear ghostInkAt alpha>=0.30 per-channel gate -> needs thicker stroke
     or higher alpha than 0.4/1px (calib says 1px drawLine fails at ALL alphas
     tested up to 0.60 because of the r-channel floor; annulus ring DOES pass).
