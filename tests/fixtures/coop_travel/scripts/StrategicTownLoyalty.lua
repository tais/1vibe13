-- Test-owned campaign content, not the installed Arulco campaign script.
-- The only event of these tests: the mercs leave the militia of (9,1) behind.
function HandleGlobalLoyaltyEvent(event, x, y, z)
    assert(x == 9 and y == 1 and z == 0)
end
