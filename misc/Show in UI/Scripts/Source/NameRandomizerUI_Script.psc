Scriptname NameRandomizerUI_Script extends ReferenceAlias

; Path to the movie with the button, inside the RaceSex menu.
String buttonMovie

Event OnInit()
    Init()
EndEvent

Event OnPlayerLoadGame()
    Init()
EndEvent

Function Init()
    RegisterForMenu("RaceSex Menu")
    ; we didn't register in time and menu is already open
    If UI.IsMenuOpen("RaceSex Menu")
        OnMenuOpen("RaceSex Menu")
    EndIf
EndFunction

Event OnMenuOpen(String asMenuName)
    string[] args = new string[2]
    args[0] = "NameRandomizerUI"
    args[1] = Utility.RandomInt(1000, 10000)
    UI.InvokeStringA( asMenuName, "_root.createEmptyMovieClip", args)
    UI.InvokeString( asMenuName, "_root." + args[0] + ".loadMovie", args[0] + ".swf")
    RegisterForModEvent("NameRandomizerUI_ButtonPress", "OnButtonPress")
    RegisterForModEvent("PlayerNameRandomizer_HotkeysChanged", "OnHotkeysChanged")
    buttonMovie = "_root." + args[0] + ".Menu_mc"
    If ! Game.IsPluginInstalled("RaceMenu.esp")
        Utility.Wait(0.5)
        UI.InvokeString(asMenuName, "_root." + args[0] + ".Menu_mc.setPlayerName", Game.GetPlayer().GetDisplayName())
    EndIf
    ShowHotkey()
EndEvent

Event OnHotkeysChanged(string eventName, string strArg, float numArg, Form formArg)
    ShowHotkey()
EndEvent

Event OnButtonPress(string eventName, string strArg, float numArg, Form formArg)
    ; Asks the plugin directly instead of faking a press of its hotkey.
    PlayerNameRandomizer.GenerateName()
EndEvent

Event OnMenuClose(String asMenuName)
    UnregisterForModEvent("NameRandomizerUI_ButtonPress")
    UnregisterForModEvent("PlayerNameRandomizer_HotkeysChanged")
EndEvent

; Makes the button show the key configured in the plugin, instead of the one from NameRandomizerUI.txt.
Function ShowHotkey()
    Int keyCode = PlayerNameRandomizer.GetGenerateKey()
    If keyCode <= 0
        Return
    EndIf

    String menu = "RaceSex Menu"
    String button = buttonMovie + ".mc"
    Bool raceMenu = Game.IsPluginInstalled("RaceMenu.esp")

    ; The button is created some time after the movie is requested.
    String probe = button + ".Hotkey_mc._currentframe"
    If raceMenu
        probe = button + "._keyCodes.length"
    EndIf
    Int attempts = 0
    While UI.GetInt(menu, probe) <= 0
        attempts += 1
        If attempts > 50 || !UI.IsMenuOpen(menu)
            Debug.Trace("NameRandomizerUI: the button didn't appear, its key was not updated.")
            Return
        EndIf
        Utility.WaitMenuMode(0.1)
    EndWhile

    If raceMenu
        UI.SetInt(menu, button + "._keyCodes.0", keyCode)
        UI.Invoke(menu, button + ".update")
        ; Other buttons move to fit the new icon.
        UI.InvokeBool(menu, "_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.textEntry.updateButtons", true)
    Else
        UI.InvokeInt(menu, button + ".Hotkey_mc.gotoAndStop", keyCode)
    EndIf
EndFunction
