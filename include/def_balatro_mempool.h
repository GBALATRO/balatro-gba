#include "card.h"
#include "game/common_ui.h"
#include "joker.h"
#include "list.h"
#include "pack.h"
#include "skip_tag.h"
#include "sprite.h"

POOL_ENTRY(Sprite, MAX_SPRITES, IWRAM);
POOL_ENTRY(Joker, MAX_ACTIVE_JOKERS, EWRAM);
POOL_ENTRY(JokerObject, MAX_ACTIVE_JOKERS, IWRAM);
POOL_ENTRY(Card, MAX_CARDS, EWRAM);
POOL_ENTRY(CardObject, MAX_CARDS_ON_SCREEN, IWRAM);
POOL_ENTRY(Pack, MAX_SHOP_PACKS, EWRAM);
POOL_ENTRY(PackObject, MAX_SHOP_PACKS, IWRAM);
POOL_ENTRY(SkipTag, MAX_SKIP_TAGS, EWRAM);
POOL_ENTRY(ListNode, MAX_LIST_NODES, EWRAM);
