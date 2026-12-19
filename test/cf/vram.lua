-- vram.lua: the Channel F's video RAM (the region :vram, 8,192 bytes) and
-- the cartridge's RAM (the save item m_ram of the slot's board, :cartslot:chess
-- or :cartslot:maze and so on, when the
-- board has one: Schach's 2K, or the 2102's 1,024 bits a byte each) at
-- each frame's end, to VRAM_OUT. Neither is read through the bus.
local out = assert(io.open(assert(os.getenv("VRAM_OUT"), "vram.lua: VRAM_OUT"), "wb"))
local vram = manager.machine.memory.regions[":vram"]
local cram
for tag, dev in pairs(manager.machine.devices) do
    if tag:find("^:cartslot:") then
        for name, index in pairs(dev.items) do
            if name == "0/m_ram" then cram = emu.item(index) end
        end
    end
end
local stop = emu.add_machine_stop_notifier(function() out:close() end)
return { stop = stop, frame = function(n)
    local t = {}
    for a = 0, vram.size - 1 do t[#t + 1] = string.char(vram:read_u8(a)) end
    if cram then
        for i = 0, cram.count - 1 do t[#t + 1] = string.char(cram:read(i)) end
    end
    out:write(table.concat(t))
end }
