#include "GameData.h"

#include "actor/Player/PlayerParamsLoader.h"

void GameData::Load() {
  stageCatalog_.Load();
  itemCatalog_.Load();
  ratingCatalog_.Load();
  bulletCatalog_.Load();
  bossBalanceCatalog_.Load();
  playerParams_ = PlayerParamsLoader::Load();
  cloudCatalog_.Load();
  stageProgress_.Load();
  inheritanceState_.Load();
}
