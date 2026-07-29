#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "QuestStateProvider.generated.h"

/**
 * Контракт интеграции с внешним миром (инвентарь / состояние локаций / любая статистика).
 * Плагин НЕ хранит эти данные сам (слабая связность): при взятии квеста менеджер спрашивает
 * провайдера GetCountForTag(TargetTag) и ретроактивно подтягивает прогресс целей нулевого этапа.
 * Реализацию пишет потребитель плагина (его инвентарь); для прогона — заглушка на стенд-актёре.
 */
UINTERFACE(MinimalAPI, BlueprintType)
class UQuestStateProvider : public UInterface
{
	GENERATED_BODY()
};

class IQuestStateProvider
{
	GENERATED_BODY()

public:
	/** Сколько единиц ресурса/состояния по тегу доступно СЕЙЧАС (Collect=предмет в инвентаре,
		Reach=1 если игрок в локации иначе 0, и т.п.). Возврат <=0 = ничего не подтягивать. */
	UFUNCTION(BlueprintNativeEvent, Category = "Quest")
	int32 GetCountForTag(FName Tag) const;
	virtual int32 GetCountForTag_Implementation(FName Tag) const { return 0; }
};