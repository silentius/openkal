/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

namespace openkal::protocol {

    // Stable numeric values in OpenKal's independently maintained wire interface.

    enum class S2C : std::uint8_t {
        SiegeGunSet = 0,
        SiegeGunControl,
        ReqGuid,
        ReqCrc,
        ItemInfo,
        PutOnItem,
        PutOffItem,
        InsertItem,
        TrashItem,
        UpdateItemNum,
        SkillAddValue,
        SkillRedistribute,
        PkBulletinInfo,
        GetStallInfo,
        Mora,
        Notice,
        SkillInfo,
        PlayerInfo,
        Frd,
        Mail,
        LuckyBlow,
        MStateEx,
        MapState,
        ChangeFace,
        PlayerAnimation,
        DelPlayerInfo,
        RestorePlayer,
        AnsLoad,
        AnsStart,
        AnsRestart,
        Alive,
        GetMyTelPt,
        SetMyTelPt,
        MoveBefore,
        MovePlayerOn,
        MovePlayerEnd,
        MoveMonsterOn,
        MoveMonsterEnd,
        MoveNpcOn,
        MoveNpcEnd,
        MoveHorseOnReserved,
        MoveHorseEndReserved,
        Code,  // 42 ? handshake challenge
        AnsLogin,
        AnsNewPlayer,
        Close,
        GState,
        Pet,
        TooJun,
        Kal21,
        CreatePlayer,
        CreateMonster,
        CreateNpc,
        CreateHorseReserved,
        CreateItem,
        RemovePlayer,
        RemoveMonster,
        RemoveNpc,
        RemoveHorseReserved,
        RemoveItem,
        Chatting,
        Action,
        Attack,
        Skill,
        InfoDie,
        Defense,
        Property,
        Message,
        MessageV,
        UpdateProperty,
        Teleport,
        MState,
        UpdateMProperty,
        Effect,
        SendHtml,
        AskTrade,
        ItemList,
        OpenTrade,
        CloseTrade,
        ShowOffItem,
        AnsTradeItem,
        SkillUp,
        AskParty,
        PartyMemPos,
        PartyInfo,
        UpdateParty,
        SaveQuest,
        QuestInfo,
        StorageInfo,
        InsertSItem,
        UpdateSItemNum,
        UpdateItemEnd,
        UpdateItemInfo,
        AnsGameExit,
        Guild,
        MessagePk,
        AskPvp,
        AnsCopyPlayer,
        BillingInfo,
        BillingAlert,
        Mlm,
        MoveDashPlayerOn,
        MoveDashPlayerEnd,
        Shortcut,
        EffectMix,
        Mix,
        Riding,
        RidingCache,
        ExpEventState,          // OpenKal community noticeboard snapshot.
        TalentTree,             // OpenKal talent selection and Beacon state.
        PlayerOptions,          // OpenKal selected-player context actions.
        TradingPost,            // OpenKal anonymous marketplace.
        TradingPostCollection,  // OpenKal pending market collection indicator.
        TradingPostPickup,      // OpenKal committed market pickup receipt.
        ClockSync,              // OpenKal server clock, session duration and event schedule.
        SortInventory,          // Request: section byte; reply: section byte and committed flag.
        StorageMoney,           // OpenKal account storage balance.
        PvpStatus,              // OpenKal observer-specific PvP state.
        AssassinList,           // OpenKal Town Board snapshot.
        HonorStatus,            // OpenKal personal Honor and Reward Points.
        PvpTargetHealth,        // OpenKal selected PvP opponent's health.
        TriangularBattle,       // OpenKal battlefield scoreboard and objective carriers.
        End,
    };

    enum class C2S : std::uint8_t {
        RestorePlayer = 0,
        AckGuid,
        Login,
        AckCrc,
        NewPlayer,
        Alive,
        CopyPlayer,
        DelPlayer,
        Connect,  // 8
        AnsCode,  // 9
        LoadPlayer,
        Start,
        ExGeumjunJamojun,
        TooJun,
        Kal21,
        Attack,
        Skill,
        Chatting,
        Teleport,
        Restart,
        MoveOn,
        MoveEnd,
        AskNpc,
        ItemList,
        BuyItem,
        SellItem,
        DropItem,
        GameExit,
        ShowOffItem,
        Action,
        UpdateProperty,
        Rest,
        PickupItem,
        UseItem,
        AskTrade,
        AnsAskTrade,
        CancelTrade,
        Revival,
        SiegeGun,
        SiegeGunSet,
        SiegeGunControl,
        LearnSkill,
        SkillUp,
        PreSkill,
        AskParty,
        AnsAskParty,
        Guild,
        LeaveParty,
        ExileParty,
        PutInStorage,
        PutOutStorage,
        Quest,
        StorageInfo,
        Pet,
        AnnualEventRest,
        AnnualEventNew,
        SaveRevivalPt,
        EnchantItem,
        SetStallInfo,
        Mod2ndJob,
        UpperChanceStone,
        PlayerAnimation,
        TradeItem,
        TrashItem,
        Frd,
        PutOnItem,
        PutOffItem,
        SwitchStall,
        Event,
        QuestJobEnd,
        GetStallInfo,
        BuyItemAtStall,
        Mora,
        Cooking,
        AnsRevivalSkill,
        SkillRedistribute,
        Bokjoomuny,
        Danji,
        InitialStats,
        PkBulletinInfo,
        AskPvp,
        AnsAskPvp,
        Transform,
        Bless,
        TransformSkill,
        Mlm,
        MoveDashOn,
        MoveDashEnd,
        PkStatus,
        Shortcut,
        SetMyTelPt,
        UpgradeItem,
        Mail,
        CancelItemMonster,
        GetItemMonster,
        ChangeGuildName,
        ChangePlayerName,
        Npc,
        Mixing,
        Riding,
        TalentTree,       // OpenKal talent selection and Beacon state.
        PlayerOptions,    // OpenKal selected-player context actions.
        TradingPost,      // OpenKal anonymous marketplace.
        SortInventory,    // Request: section byte; reply: section byte and committed flag.
        StorageMoney,     // OpenKal account storage Geon transfer.
        PvpTargetHealth,  // OpenKal PvP health subscription for the selected opponent.
        End,
    };

    static_assert(static_cast<int>(S2C::Code) == 42, "S2C_CODE ordinal drift");
    static_assert(static_cast<int>(C2S::Connect) == 8, "C2S_CONNECT ordinal drift");
    static_assert(static_cast<int>(C2S::AnsCode) == 9, "C2S_ANS_CODE ordinal drift");

}  // namespace openkal::protocol
