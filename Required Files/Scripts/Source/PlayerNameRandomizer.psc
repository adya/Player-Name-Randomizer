Scriptname PlayerNameRandomizer Hidden
{Functions of the Player Name Randomizer SKSE plugin.}

; Returns a random name for the player's current race and sex, using the same settings as the hotkey.
; The character is not renamed. Returns an empty string when no name can be picked.
String Function GetRandomName() global native

; Puts a random name into the name field of the RaceSex menu, same as the hotkey.
; Returns False when the menu is not open. The field is filled shortly after the function returns.
Bool Function GenerateName() global native

; Key code of the hotkey that generates a name, as used by SKSE's Input script. For a combination it's the main key.
; Returns -1 when there is no valid hotkey. The mod event PlayerNameRandomizer_HotkeysChanged is sent when hotkeys change.
Int Function GetGenerateKey() global native
