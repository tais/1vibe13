-- Test-owned campaign content, not the installed Arulco campaign script.
-- The native arrival callback must invoke the real Lua bridge with these args.
function HandleSectorLiberation(x, y, z, firstTime)
    -- Only A10 sees a second squad walk in after the first visit.
    assert(x >= 9 and x <= 11 and y == 1 and z == 0 and (firstTime or x == 10))
    if not firstTime then return end
    -- Distinguish the outward journey from a native retreat's return leg.
    AddVolunteers(x == 10 and 7 or 11)
end
