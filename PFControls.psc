Scriptname PFControls Native Hidden

String Function LampStatus() Global Native
Int Function LampGroup() Global Native
Bool Function Confirm(Int op) Global Native
Function ToggleCompare() Global Native
Function ApplyNow() Global Native

Function Status() Global
    Debug.Notification(LampStatus())
EndFunction

Function Compare() Global
    ToggleCompare()
EndFunction

Function Bounce() Global
    If Protect(8)
        Return
    EndIf
    If Personal()
        MCM.SetModSettingBool("PlayerFlashlight", "bBounce:Main", !MCM.GetModSettingBool("PlayerFlashlight", "bBounce:Main"))
        ApplyNow()
    EndIf
EndFunction

Bool Function Personal() Global
    If !MCM.GetModSettingBool("PlayerFlashlight","bEnabled:Main") || !MCM.GetModSettingBool("PlayerFlashlight","bAdvanced:Main") || MCM.GetModSettingInt("PlayerFlashlight","iMode:Main") != 0
        Debug.Notification("请启用高级调整，使用个人或全套预设")
        Return False
    EndIf
    Return True
EndFunction

Function Dim() Global
    Adjust(-5)
EndFunction
Function Bright() Global
    Adjust(5)
EndFunction
Function Adjust(Int amount) Global
    If Protect(1)
        Return
    EndIf
    If !Personal()
        Return
    EndIf
    If !MCM.GetModSettingBool("PlayerFlashlight","bBrightness:Main")
        Debug.Notification("请先开启调整直射亮度")
        Return
    EndIf
    String prefix = ""
    String label = "通用"
    Int g = LampGroup()
    If g == -1
        Debug.Notification("当前灯具已排除")
        Return
    ElseIf g == 1
        prefix = "Pip"
        label = "哔哔小子"
    ElseIf g == 2
        prefix = "Head"
        label = "头灯"
    ElseIf g == 3
        prefix = "Armor"
        label = "动力甲"
    ElseIf g == 4
        prefix = "Gun"
        label = "枪灯"
    EndIf
    String settingID = "i" + prefix + "Brightness:Main"
    Int value = MCM.GetModSettingInt("PlayerFlashlight",settingID) + amount
    If value < 1
        value = 1
    ElseIf value > 150
        value = 150
    EndIf
    MCM.SetModSettingInt("PlayerFlashlight",settingID,value)
    ApplyNow()
    Debug.Notification(label + "亮度 " + value + "%")
EndFunction

String[] Function PresetAction(Int op, Int slot, Int[] input, String[] db) Global Native
Int[] Function DecodeMain(String encoded) Global Native
Bool Function IsLocked(String token, Int index) Global Native
Bool Function BeginEdit() Global Native
Function EndEdit() Global Native

Bool Function Protect(Int category) Global
    If IsLocked(MCM.GetModSettingString("PlayerFlashlight","sSession:Library"), category)
        If category == -1
            Debug.Notification("请先在全套预设页切回个人设置")
        Else
            Debug.Notification("该项锁定了个人值，请先解除分类锁")
        EndIf
        Return True
    EndIf
    Return False
EndFunction

String[] Function FieldNames() Global Native
Int[] Function FieldFlags() Global Native

Int[] Function ReadFields(String part) Global
    String[] names = FieldNames()
    Int[] flags = FieldFlags()
    Int[] data = new Int[84]
    Int i = 0
    While i < names.Length
        String fieldID = names[i] + ":" + part
        If flags[i] == 1
            data[i] = MCM.GetModSettingBool("PlayerFlashlight",fieldID) as Int
        Else
            data[i] = MCM.GetModSettingInt("PlayerFlashlight",fieldID)
        EndIf
        i += 1
    EndWhile
    Return data
EndFunction

Bool Function WriteFields(String part, Int[] old, Int[] data) Global
    String[] names = FieldNames()
    Int[] flags = FieldFlags()
    If !data || data.Length != names.Length
        Debug.Notification("手电参数解码失败")
        Return False
    EndIf
    Int i = 0
    While i < names.Length
        If old[i] != data[i]
            String fieldID = names[i] + ":" + part
            Int actual = 0
            If flags[i] == 1
                MCM.SetModSettingBool("PlayerFlashlight",fieldID,data[i] as Bool)
                actual = MCM.GetModSettingBool("PlayerFlashlight",fieldID) as Int
            Else
                MCM.SetModSettingInt("PlayerFlashlight",fieldID,data[i])
                actual = MCM.GetModSettingInt("PlayerFlashlight",fieldID)
            EndIf
            If actual != data[i]
                Debug.Notification("手电参数写入失败 " + fieldID)
                Return False
            EndIf
        EndIf
        i += 1
    EndWhile
    Return True
EndFunction

String[] Function LibraryKeys() Global
    String[] fields = new String[12]
    fields[0] = "sSession:Library"
    fields[1] = "sPersonal:Library"
    fields[2] = "sBase:Library"
    fields[3] = "sDraft:Library"
    fields[4] = "sSlot1:Library"
    fields[5] = "sSlot2:Library"
    fields[6] = "sSlot3:Library"
    fields[7] = "sSlot4:Library"
    fields[8] = "sSlot5:Library"
    fields[9] = "sSlot6:Library"
    fields[10] = "sSlot7:Library"
    fields[11] = "sSlot8:Library"
    Return fields
EndFunction

Function Execute(Int op) Global
    If !BeginEdit()
        Debug.Notification("手电正在处理上一次操作")
        Return
    EndIf
    Edit(op)
    EndEdit()
EndFunction

Function Edit(Int op) Global
    Int slot = MCM.GetModSettingInt("PlayerFlashlight","iSlot:Library") + 1
    String[] fields = LibraryKeys()
    String[] db = new String[12]
    Int i = 0
    While i < 12
        If i >= 4
            String num = (i - 3) as String
            If MCM.GetModSettingInt("PlayerFlashlight","iBank" + num + ":Library") == 1
                fields[i] = "sCopy" + num + ":Library"
            EndIf
        EndIf
        db[i] = MCM.GetModSettingString("PlayerFlashlight",fields[i])
        i += 1
    EndWhile
    Int[] old = ReadFields("Main")
    String[] reply = PresetAction(op,slot,old,db)
    If !reply || reply.Length == 0
        Debug.Notification("手电预设没有返回结果，请检查插件版本")
        Return
    EndIf
    If reply.Length == 1
        Debug.Notification(reply[0])
        Return
    EndIf
    If op == 24
        If WriteFields("Snapshot",ReadFields("Snapshot"),DecodeMain(reply[0]))
            MCM.SetModSettingBool("PlayerFlashlight","bSaved:Snapshot",True)
            Debug.Notification("已保存当前照明快照")
        EndIf
        Return
    EndIf
    If reply.Length != 14
        Debug.Notification("预设响应格式无效")
        Return
    EndIf
    ; Publish the session selector only after writing its backing values.
    i = 11
    While i >= 0
        If i == 0
            If !WriteFields("Main",old,DecodeMain(reply[12]))
                Return
            EndIf
        EndIf
        If reply[i] != db[i]
            If i >= 4
                ; Write into the inactive copy first. Only a verified write
                ; may change the slot selector, including on deletion.
                String suffix = ((i - 3) as String) + ":Library"
                String bankKey = "iBank" + suffix
                Int bank = 1 - MCM.GetModSettingInt("PlayerFlashlight",bankKey)
                String dest = "sSlot" + suffix
                If bank == 1
                    dest = "sCopy" + suffix
                EndIf
                MCM.SetModSettingString("PlayerFlashlight",dest,reply[i])
                If MCM.GetModSettingString("PlayerFlashlight",dest) != reply[i]
                    Debug.Notification("保存失败，原槽位未改动 " + dest)
                    Return
                EndIf
                MCM.SetModSettingInt("PlayerFlashlight",bankKey,bank)
                If MCM.GetModSettingInt("PlayerFlashlight",bankKey) != bank
                    Debug.Notification("保存失败，无法切换槽位 " + bankKey)
                    Return
                EndIf
                fields[i] = dest
            Else
                MCM.SetModSettingString("PlayerFlashlight",fields[i],reply[i])
            EndIf
            If MCM.GetModSettingString("PlayerFlashlight",fields[i]) != reply[i]
                Debug.Notification("手电保存失败 " + fields[i])
                Return
            EndIf
        EndIf
        i -= 1
    EndWhile
    MCM.RefreshMenu()
    ApplyNow()
    Debug.Notification(reply[13])
EndFunction

Function SaveProfile() Global
    If !Confirm(1)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    Execute(24)
EndFunction

Function LoadProfile() Global
    If Protect(-1)
        Return
    EndIf
    If !MCM.GetModSettingBool("PlayerFlashlight","bSaved:Snapshot")
        Debug.Notification("尚未保存快照")
        Return
    EndIf
    If !Confirm(2)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    If !WriteFields("Main",ReadFields("Main"),ReadFields("Snapshot"))
        Return
    EndIf
    ApplyNow()
    MCM.RefreshMenu()
    Debug.Notification("已载入手电快照")
EndFunction

Function Defaults() Global
    If Protect(-1)
        Return
    EndIf
    If !Confirm(3)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bEnabled:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bExtend:Main",True)
    MCM.SetModSettingInt("PlayerFlashlight","iDistance:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bAdvanced:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bNear:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iRetain:Main",60)
    MCM.SetModSettingInt("PlayerFlashlight","iNear:Main",30)
    MCM.SetModSettingBool("PlayerFlashlight","bCurve:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iStart:Main",79)
    MCM.SetModSettingInt("PlayerFlashlight","iSpeed:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bCone:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iSize:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bSoft:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iSoft:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bTint:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iRed:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iGreen:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iBlue:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bBounce:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iBounce:Main",8)
    MCM.SetModSettingInt("PlayerFlashlight","iSpread:Main",30)
    MCM.SetModSettingInt("PlayerFlashlight","iReach:Main",15)
    MCM.SetModSettingInt("PlayerFlashlight","iSmooth:Main",120)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectGun:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectArmor:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectPip:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectHead:Main",True)
    MCM.SetModSettingInt("PlayerFlashlight","iRate:Main",30)
    MCM.SetModSettingInt("PlayerFlashlight","iGunMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bGunBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iGunBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bGunDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iGunDistance:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iArmorMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bArmorBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iArmorBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bArmorDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iArmorDistance:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iPipMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bPipBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iPipBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bPipDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iPipDistance:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iHeadMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bHeadBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iHeadBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bHeadDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iHeadDistance:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bUnknown:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bFit:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iY1:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iX1:Main",5)
    MCM.SetModSettingInt("PlayerFlashlight","iY2:Main",80)
    MCM.SetModSettingInt("PlayerFlashlight","iX2:Main",15)
    MCM.SetModSettingInt("PlayerFlashlight","iY3:Main",55)
    MCM.SetModSettingInt("PlayerFlashlight","iX3:Main",50)
    MCM.SetModSettingInt("PlayerFlashlight","iY4:Main",30)
    MCM.SetModSettingInt("PlayerFlashlight","iX4:Main",80)
    MCM.SetModSettingInt("PlayerFlashlight","iShadow:Main",0)
    MCM.SetModSettingInt("PlayerFlashlight","iSoftShadow:Main",65)
    MCM.SetModSettingInt("PlayerFlashlight","iDepth:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iWidth:Main",6)
    MCM.SetModSettingBool("PlayerFlashlight","bLimitShadow:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iShadowDistance:Main",40)
    MCM.SetModSettingBool("PlayerFlashlight","bBias:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iBias:Main",50)
    MCM.SetModSettingBool("PlayerFlashlight","bAlign:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iAlign:Main",2)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignThird:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignFirst:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignYaw:Main",0)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignPitch:Main",0)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignMs:Main",50)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignAuto:Main",True)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignMeters:Main",30)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignPip:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignArmor:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignHead:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignGun:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignDebug:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bLog:Main",False)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function Page1() Global
    If Protect(-1)
        Return
    EndIf
    If !Confirm(4)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bEnabled:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bExtend:Main",True)
    MCM.SetModSettingInt("PlayerFlashlight","iDistance:Main",100)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function Page2() Global
    If Protect(-1)
        Return
    EndIf
    If !Confirm(5)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bAdvanced:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bNear:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iRetain:Main",60)
    MCM.SetModSettingInt("PlayerFlashlight","iNear:Main",30)
    MCM.SetModSettingBool("PlayerFlashlight","bCurve:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iStart:Main",79)
    MCM.SetModSettingInt("PlayerFlashlight","iSpeed:Main",100)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function Page3() Global
    If !Confirm(6)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bCone:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iSize:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bSoft:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iSoft:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bTint:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iRed:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iGreen:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iBlue:Main",100)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function Page4() Global
    If !Confirm(7)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bBounce:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iBounce:Main",8)
    MCM.SetModSettingInt("PlayerFlashlight","iSpread:Main",30)
    MCM.SetModSettingInt("PlayerFlashlight","iReach:Main",15)
    MCM.SetModSettingInt("PlayerFlashlight","iSmooth:Main",120)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectGun:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectArmor:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectPip:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bReflectHead:Main",True)
    MCM.SetModSettingInt("PlayerFlashlight","iRate:Main",30)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function Page5() Global
    If !Confirm(8)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingInt("PlayerFlashlight","iGunMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bGunBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iGunBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bGunDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iGunDistance:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iArmorMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bArmorBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iArmorBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bArmorDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iArmorDistance:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iPipMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bPipBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iPipBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bPipDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iPipDistance:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iHeadMode:Main",0)
    MCM.SetModSettingBool("PlayerFlashlight","bHeadBrightness:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iHeadBrightness:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bHeadDistance:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iHeadDistance:Main",100)
    MCM.SetModSettingBool("PlayerFlashlight","bUnknown:Main",True)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function Page6() Global
    If !Confirm(9)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bFit:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iY1:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iX1:Main",5)
    MCM.SetModSettingInt("PlayerFlashlight","iY2:Main",80)
    MCM.SetModSettingInt("PlayerFlashlight","iX2:Main",15)
    MCM.SetModSettingInt("PlayerFlashlight","iY3:Main",55)
    MCM.SetModSettingInt("PlayerFlashlight","iX3:Main",50)
    MCM.SetModSettingInt("PlayerFlashlight","iY4:Main",30)
    MCM.SetModSettingInt("PlayerFlashlight","iX4:Main",80)
    MCM.RefreshMenu()
    Debug.Notification("手电设置已重置")
EndFunction

Function ResetShadows() Global
    If !Confirm(10)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingInt("PlayerFlashlight","iShadow:Main",0)
    MCM.SetModSettingInt("PlayerFlashlight","iSoftShadow:Main",65)
    MCM.SetModSettingInt("PlayerFlashlight","iDepth:Main",100)
    MCM.SetModSettingInt("PlayerFlashlight","iWidth:Main",6)
    MCM.SetModSettingBool("PlayerFlashlight","bLimitShadow:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iShadowDistance:Main",40)
    MCM.SetModSettingBool("PlayerFlashlight","bBias:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iBias:Main",50)
    MCM.RefreshMenu()
    Debug.Notification("阴影设置已重置")
EndFunction

Function ResetAim() Global
    If !Confirm(11)
        Debug.Notification("请在 5 秒内再次点击确认")
        Return
    EndIf
    MCM.SetModSettingBool("PlayerFlashlight","bAlign:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iAlign:Main",2)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignThird:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignFirst:Main",False)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignYaw:Main",0)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignPitch:Main",0)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignMs:Main",50)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignAuto:Main",True)
    MCM.SetModSettingInt("PlayerFlashlight","iAlignMeters:Main",30)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignPip:Main",True)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignArmor:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignHead:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignGun:Main",False)
    MCM.SetModSettingBool("PlayerFlashlight","bAlignDebug:Main",False)
    MCM.RefreshMenu()
    Debug.Notification("方向修正已重置")
EndFunction

Function ProfileOp20() Global
    Execute(20)
EndFunction

Function ProfileOp0() Global
    Execute(0)
EndFunction

Function ProfileOp22() Global
    Execute(22)
EndFunction

Function ProfileOp1() Global
    Execute(1)
EndFunction

Function ProfileOp2() Global
    Execute(2)
EndFunction

Function ProfileOp3() Global
    Execute(3)
EndFunction

Function ProfileOp4() Global
    Execute(4)
EndFunction

Function ProfileOp5() Global
    Execute(5)
EndFunction

Function ProfileOp6() Global
    Execute(6)
EndFunction

Function ProfileOp7() Global
    Execute(7)
EndFunction

Function ProfileOp8() Global
    Execute(8)
EndFunction

Function ProfileOp9() Global
    Execute(9)
EndFunction

Function ProfileOp10() Global
    Execute(10)
EndFunction

Function ProfileOp11() Global
    Execute(11)
EndFunction

Function ProfileOp12() Global
    Execute(12)
EndFunction

Function ProfileOp13() Global
    Execute(13)
EndFunction

Function ProfileOp14() Global
    Execute(14)
EndFunction

Function ProfileOp15() Global
    Execute(15)
EndFunction

Function ProfileOp16() Global
    Execute(16)
EndFunction

Function ProfileOp25() Global
    Execute(25)
EndFunction

Function ProfileOp26() Global
    Execute(26)
EndFunction

Function ProfileOp27() Global
    Execute(27)
EndFunction

Function ProfileOp21() Global
    Execute(21)
EndFunction

Function ProfileOp17() Global
    Execute(17)
EndFunction

Function ProfileOp18() Global
    Execute(18)
EndFunction

Function ProfileOp19() Global
    Execute(19)
EndFunction

Function ProfileOp23() Global
    Execute(23)
EndFunction

Function ProfileOp30() Global
    Execute(30)
EndFunction

Function ProfileOp31() Global
    Execute(31)
EndFunction

Function ProfileOp32() Global
    Execute(32)
EndFunction

Function ProfileOp33() Global
    Execute(33)
EndFunction

Function ProfileOp34() Global
    Execute(34)
EndFunction

Function ProfileOp35() Global
    Execute(35)
EndFunction

Function ProfileOp36() Global
    Execute(36)
EndFunction

Function ProfileOp37() Global
    Execute(37)
EndFunction

Function ProfileOp38() Global
    Execute(38)
EndFunction

Function ProfileOp39() Global
    Execute(39)
EndFunction
