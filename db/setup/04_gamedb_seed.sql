-- Step 4: Minimal baseline seed data for GoonzuSpecial01 world startup.
USE [GoonzuSpecial01];
GO

IF OBJECT_ID(N'dbo.tbl_GameTime', N'U') IS NOT NULL
BEGIN
    IF NOT EXISTS (SELECT 1 FROM dbo.tbl_GameTime WHERE reg_seq = 1)
    BEGIN
        INSERT INTO dbo.tbl_GameTime ([reg_seq], [Year], [Month], [Day], [Hour], [Minute])
        VALUES (1, 1600, 1, 1, 12, 0);
    END
END
GO

IF OBJECT_ID(N'dbo.tbl_System', N'U') IS NOT NULL
BEGIN
    IF NOT EXISTS (SELECT 1 FROM dbo.tbl_System)
    BEGIN
        INSERT INTO dbo.tbl_System (
            [LastAssetsUpdateDay], [LastStockDistributionVillageUnique],
            [InstanceProfitVillage], [InstanceProfitMoney], [WorldMoneyPrice],
            [VillageBankruptcyDate], [ServerBufKind], [ForeignMerchantTotalMoney],
            [ForeignMerchantLimitMoney], [FourLeafUnique],
            [ForeignMerchantLimitUpPercent], [ForeignMerchantLimitDownPercent],
            [SystemBuyItemNowMoney], [BalanceCurrency]
        )
        VALUES (0, 0, 0, 0, 0, 0, 0, 0, 100000000, 0, 0, 0, 0, 0);
    END
END
GO
