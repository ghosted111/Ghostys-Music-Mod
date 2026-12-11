--!strict
-- Ghostys Music Mod: radio wheel companion (V1).
--
-- The native plugin (plugins/ghostys-music.asi) plays the YouTube station's
-- audio, but only VISE's Luau runtime can put a station on the game's own radio
-- wheel (vise.gameui.radio.station_add). This script adds that station and tells
-- the plugin which wheel slot it occupies, through this script's vise.storage
-- file (<scripts>/.data/ghostys_music_station.json), which the plugin reads.
--
-- Nothing here touches money, inventory, appearance or the save. Delete this
-- file to remove the station from the wheel; the plugin then keeps the hotkey
-- mode only (see plugins/ghostys-music/ghostys-music.ini, [youtube] activation).
--
-- Known VISE behaviour (docs/ui/radio.md in VISE): a new station replaces a
-- visible stock slot, WKTT (index 20) first, for the rest of the session. The
-- station the game shows there is silent; the plugin supplies the audio.

-- ---------------------------------------------------------------- settings
local STATION_LABEL = "Ghostys YouTube Radio"
-- Optional tile picture, a PNG relative to the scripts folder (nil = none).
local STATION_PICTURE: string? = "ghostys_music/station_tile.png"
-- How long to keep retrying while the game UI or the radio is not ready yet.
local RETRY_MS = 2000
local MAX_RETRIES = 90 -- three minutes of loading screens

-- ---------------------------------------------------------------- state
local station_id: number? = nil
local picture_key: string? = nil
-- The sandbox has no os library; a random token is enough to tell runs apart.
local nonce = string.format("%06d%06d", math.random(0, 999999), math.random(0, 999999))

-- vise.storage writes the file once per key, and the plugin may read it between
-- two writes. So "ready" is written last (after its slot fields), and leaving
-- "ready" is written first (before the slot fields are removed).
local function publish(state: string, fields: { [string]: string }?)
    if state ~= "ready" then
        vise.storage.set("state", state)
    end
    vise.storage.set("nonce", nonce)
    vise.storage.set("label", STATION_LABEL)
    for _, k in { "station_hash", "station_index", "slot_source", "reason" } do
        local v = if fields then fields[k] else nil
        vise.storage.set(k, v) -- nil removes the key
    end
    if state == "ready" then
        vise.storage.set("state", state)
    end
end

local function hex32(n: number): string
    return string.format("0x%08X", n)
end

-- Station name hashes by wheel index, read through the documented natives.
local function read_station_table(): { number }?
    local ok, count = pcall(vise.native.call, "AUDIO::GET_NUM_UNLOCKED_RADIO_STATIONS", "->i32")
    if not ok or type(count) ~= "number" or count <= 0 or count > 255 then
        return nil
    end
    local names: { number } = {}
    for i = 0, count - 1 do
        local ok_n, h = pcall(vise.native.call, "AUDIO::GET_RADIO_STATION_NAME", "i32->u32", i)
        if not ok_n or type(h) ~= "number" then
            return nil
        end
        names[i + 1] = h
    end
    return names
end

local function cleanup(reason: string)
    if station_id ~= nil and type(vise.gameui) == "table" then
        -- VISE cannot unlink a published wheel slot; this clears its bookkeeping.
        pcall(vise.gameui.radio.station_remove, station_id)
    end
    station_id = nil
    if picture_key ~= nil and type(vise.gameui) == "table" then
        pcall(vise.gameui.picture_release, picture_key)
        picture_key = nil
    end
    publish("pending", { reason = "companion unloaded (" .. reason .. ")" })
end

local function try_add(): (boolean, string?)
    if not vise.native.available() then
        return false, "native bridge unavailable"
    end
    if type(vise.gameui) ~= "table" or not vise.gameui.available() then
        local status = if type(vise.gameui) == "table" then tostring(vise.gameui.status()) else "absent"
        return false, "game ui not ready: " .. status
    end
    local before = read_station_table()
    if before == nil then
        return false, "radio station table not readable yet"
    end

    if STATION_PICTURE ~= nil and picture_key == nil then
        local key, perr = vise.gameui.picture_load(STATION_PICTURE, "ghostys_music_tile")
        if type(key) == "string" then
            picture_key = key
        else
            vise.log("ghostys-music: no tile picture (" .. tostring(perr) .. "); using the stock tile")
        end
    end

    local id, err = vise.gameui.radio.station_add(STATION_LABEL, picture_key)
    if type(id) ~= "number" then
        local reason = tostring(err)
        -- Refusals that will not change by retrying.
        if string.find(reason, "not_supported", 1, true) or string.find(reason, "full", 1, true) then
            publish("failed", { reason = reason })
            return true, reason
        end
        return false, "station_add: " .. reason
    end
    station_id = id

    -- The registry slot is published at once; give the game a frame to settle.
    vise.wait(250)
    local after = read_station_table() or before

    local changed: { number } = {}
    for i = 1, math.min(#before, #after) do
        if before[i] ~= after[i] then
            table.insert(changed, i - 1)
        end
    end

    local fields: { [string]: string } = {}
    local last_id = vise.storage.get("last_id")
    if #changed == 1 then
        local idx = changed[1]
        fields.station_index = tostring(idx)
        fields.station_hash = hex32(after[idx + 1])
        fields.slot_source = "observed_change"
    elseif tostring(last_id) == tostring(id) and vise.storage.get("last_index") ~= nil then
        -- Script reload: station_add returned the station we published earlier.
        fields.station_index = tostring(vise.storage.get("last_index"))
        fields.station_hash = tostring(vise.storage.get("last_hash"))
        fields.slot_source = "previous_publish"
    else
        -- The wheel's name hash did not change (VISE keeps the stock key when its
        -- text hook is off). VISE documents the first add as replacing index 20,
        -- then 19, 18, ...; the plugin re-checks the hash at that index and
        -- unbinds if it does not match.
        local idx = 21 - id
        if idx < 0 or idx >= #after then
            publish("failed", { reason = "cannot locate the wheel slot for station id " .. tostring(id) })
            return true, "slot unknown"
        end
        fields.station_index = tostring(idx)
        fields.station_hash = hex32(after[idx + 1])
        fields.slot_source = "documented_slot_order"
    end
    vise.storage.set("last_id", tostring(id))
    vise.storage.set("last_index", fields.station_index)
    vise.storage.set("last_hash", fields.station_hash)
    publish("ready", fields)
    vise.log(string.format("ghostys-music: '%s' on the wheel at index %s (%s, %s)", STATION_LABEL,
        fields.station_index, fields.station_hash, fields.slot_source))
    return true, nil
end

local done = false
local retries = 0
publish("pending", { reason = "waiting for the game" })

vise.on_tick(function(_dt: number)
    if done then
        return
    end
    local finished, why = try_add()
    if finished then
        done = true
        return
    end
    retries += 1
    if retries == 1 or retries % 10 == 0 then
        vise.log("ghostys-music: station not added yet: " .. tostring(why))
    end
    if retries >= MAX_RETRIES then
        done = true
        publish("failed", { reason = tostring(why) })
        vise.log("ghostys-music: giving up on the wheel station: " .. tostring(why))
        return
    end
    publish("pending", { reason = tostring(why) })
    vise.wait(RETRY_MS)
end)

vise.on_unload(function(reason)
    if reason == "shutdown" then
        -- Natives are not available at shutdown; just mark the handshake stale.
        publish("pending", { reason = "game shutting down" })
        return
    end
    cleanup(reason)
end)
