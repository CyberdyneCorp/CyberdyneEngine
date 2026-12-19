# Coastal breaking and swash

The world sample's optical depth and open-ocean foam already exist, but a coastal
wave keeps its offshore shape as it meets the bed. Add an opt-in, presentation-only
approximation driven by resolved terrain depth and the existing wave phase. It
shoals gently on the shelf, tapers at the shore and gives incoming crests a narrow
foam/run-up edge. It does not modify buoyancy, water fields, terrain wetness, or
the persistent open-crest foam source. This is not a full shoreline wave solver;
spray, mist, and a persistent wet-sand treatment are out of scope.

The surf of `improve-ocean-waves` has since replaced the approximation and made it the default
for detailed shaded water.
