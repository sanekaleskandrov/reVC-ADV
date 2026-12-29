-- Copy this file to games/VC/mod.lua. Press Tab to show mission earnings.
function main()
    local down = false
    while true do
        local tab = isKeyDown(9)
        if tab and not down then
            printStringNow("MISSION MONEY " .. getPlayerMoney(PLAYER_HANDLE) .. " USD", 3000)
        end
        down = tab
        wait(0)
    end
end
