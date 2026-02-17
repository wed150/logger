#include "mod/MyMod.h"
#include "mc/locale/I18n.h"
#include "mc/locale/Localization.h"
#include "ll/api/mod/RegisterHelper.h"
#include <ixwebsocket/IXNetSystem.h>
#include "mc/common/SharedPtr.h"
#include <ixwebsocket/IXWebSocket.h>
#include <ixwebsocket/IXWebSocketServer.h>
#include <ll/api/service/Bedrock.h>
#include "mc/world/Minecraft.h"
#include "mc/world/actor/player/Player.h"
#include "mc/deps/core/utility/MCRESULT.h"
#include "mc/server/commands/CommandContext.h"
#include "mc/server/commands/CommandVersion.h"
#include "mc/server/commands/MinecraftCommands.h"
#include "mc/server/commands/ServerCommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/world/Container.h"
#include "mc/world/inventory/FillingContainer.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/actor/player/PlayerInventory.h"
#include "mc/world/ContainerSizeChangeListener.h"
#include "mc/server/commands/Command.h"
#include "ll/api/form/FormBase.h"
#include "ll/api/form/SimpleForm.h"
#include "ll/api/form/CustomForm.h"
#include "ll/api/form/FormBase.h"
#include "mc/network/packet/ModalFormCancelReason.h"
#include "mc/util/LootTableUtils.h"
#include "mc/deps/core/string/HashedString.h"
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/service/Bedrock.h"

#include "mc/server/commands/CommandOutput.h"
#include "LLMoney.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/ItemStackBase.h"
#include <ll/api/event/EventBus.h>
#include <mc/world/actor/player/Player.h>
#include  "ll/api/service/PlayerInfo.h"
#include <mc/server/commands/CommandOrigin.h>
#include <mc/server/commands/PlayerPermissionLevel.h>
#include <mc/world/level/BlockPos.h>
#include <ll/api/service/Bedrock.h>
#include <mc/world/level/Level.h>
#include "mc/world/level/dimension/Dimension.h"
#include "ll/api/i18n/I18n.h"
#include <ll/api/event/command/ExecuteCommandEvent.h>
#include "mc/server/commands/PlayerCommandOrigin.h"

using namespace ll::i18n_literals;
namespace my_mod {

MyMod& MyMod::getInstance() {
    static MyMod instance;
    return instance;
}
namespace {
ll::event::ListenerPtr executeCommandEventListener;

}

bool MyMod::load() {
    getSelf().getLogger().debug("Loading...");




    return true;
}





// 商品管理相关函数
int removePlayerItems(Player* player, const std::string& itemName, int countToRemove) {
    if (!player) {
        return false; // 玩家不存在
    }

    auto slots = player->mInventory->mInventory->getSlots();

    int result = 0;

    for (size_t slot = 0; slot < slots.size() && countToRemove > 0; ++slot) {
        if (slots[slot]->getTypeName() == itemName) {
            auto count = slots[slot]->mCount;
            if (count <= countToRemove) {
                result     += count;
                countToRemove -= count;
                player->mInventory->mInventory->setItem((int)slot, ItemStack::EMPTY_ITEM());
            } else {
                result += countToRemove;
                player->mInventory->mInventory->removeItem((int)slot, countToRemove);
                countToRemove = 0;
            }
        }
    }
    player->refreshInventory();

    return result;
}

bool givePlayerItems(Player* player,std::string_view TypeName, int count) {
    // 检查玩家是否存在
    if (!player) {

        return false;
    }
    auto item = std::make_unique<ItemStack>();
    item->reinit(TypeName,count,0);
    // 检查物品是否存在
    if (!item) {
        return false;
    }

    // 获取物品的最大堆叠数量
    int maxCount = item->getMaxStackSize();
    std::vector<ItemStack> items;

    // 如果请求的数量超过最大堆叠数，则拆分为多个物品栈
    if (count > maxCount) {
        // 计算剩余不足一个完整堆叠的部分
        int remainder = count % maxCount;
        if (remainder > 0) {
            ItemStack partialItem = *item;
            partialItem.mCount = remainder;

            items.push_back(partialItem);
        }

        // 计算完整堆叠的数量
        int fullStacks = count / maxCount;
        for (int i = 0; i < fullStacks; ++i) {
            ItemStack fullItem = *item;
            fullItem.mCount = maxCount;
            items.push_back(fullItem);
        }
    } else {
        // 直接添加一个物品栈
        ItemStack singleItem = *item;
        singleItem.mCount = count;
        items.push_back(singleItem);
    }

    // 调用底层函数将物品给予玩家
    bool success = Util::LootTableUtils::givePlayer(*player, items, true);

    // 返回操作结果
    return success;
}
// 界面导航函数声明
void buyForm(Player* pl);
void sellForm(Player* pl);

// 主菜单界面
void sendShopForm(Player* pl) {
auto newForm=new ll::form::SimpleForm;
newForm->setTitle("§d商店");
    newForm->setContent("§l§b请选择操作方式:");
newForm->appendButton("买入");
newForm->appendButton("卖出");
newForm->sendTo(*pl, [pl](Player& player, int selected, ll::form::FormCancelReason reason) {
    switch (selected) {
    case 0: {
        buyForm(pl);
        break;
    }
    case 1: {
        sellForm(pl);

        break;
    }

    case -1: {
        player.sendMessage("面板已关闭");
        break;
    }

    }
});

}

// 购买相关界面
void buyThingForm(Player* pl,std::string TypeName,int Price) {
    auto newForm=new ll::form::CustomForm;
    newForm->setTitle("§D买入物品");
    newForm->appendLabel("§b物品详情: \n§b物品: §e"+TypeName+"§b\n金额: §e"+std::to_string(Price)+"§b\n你的余额: §e"+std::to_string(LLMoney_Get(pl->getXuid()))+"§b\nTIP: 请输入不超过2304的正整数");
    newForm->appendInput("amount","请输入购买数量:");
    newForm->appendToggle("goBack", "返回上一页");
    newForm->sendTo(*pl, [pl, Price, TypeName](Player& player, ll::form::CustomFormResult rst, ll::form::FormCancelReason /*reason*/) {
        if (pl) {
            auto inv = LLMoney_Get(pl->getXuid());
            try {
                // 提取 amount 字段并转换为整数
                int quantity = std::stoi(std::get<std::string>(rst->at("amount")));
                if (quantity <= 0||quantity > 2304) {
                    pl->sendMessage("无效数字，不在正确范围(0~2304)");
                }
                if (quantity <= 0) return;

                if (inv >= Price * quantity) {
                    LLMoney_Reduce(pl->getXuid(), Price * quantity);// 扣除金额
                    givePlayerItems(pl, std::string_view(TypeName), quantity);
                    pl->sendMessage("购买成功");
                } else {
                    pl->sendMessage("余额不足");
                }

                // 处理 goBack 字
                if (std::get<unsigned long long>(rst->at("goBack"))==1) {
                    buyForm(pl);
                }
            } catch (...) {
                pl->sendMessage("输入无效，请输入正整数");
            }//r


        } else {
            player.sendMessage("面板已取消");
        }
    });

}

// 出售相关界面
void sellThingForm(Player* pl,std::string TypeName,int Price) {
    int itemCount = pl->getInventory().getItemCount([TypeName](const ItemStack& item) {
    // 检查物品是否为钻石
    return item.getTypeName() == TypeName;
});
    auto newForm=new ll::form::CustomForm;
    newForm->setTitle("§d出售物品");
    newForm->appendLabel("§b物品详情: \n§b物品: §e"+TypeName+"§b\n收购价: §e"+std::to_string(Price)+"§b\n你的库存: §e"+std::to_string(itemCount)+"§b\nTIP: 请输入不超过2304的正整数");
    newForm->appendInput("amount","请输入售出数量:");
    newForm->appendToggle("goBack", "返回上一页");
    newForm->sendTo(*pl, [pl, Price, TypeName](Player& player, ll::form::CustomFormResult rst, ll::form::FormCancelReason /*reason*/) {
        if (pl) {
            auto inv = LLMoney_Get(pl->getXuid());
            try {
                // 提取 amount 字段并转换为整数
                int quantity = std::stoi(std::get<std::string>(rst->at("amount")));
                if (quantity <= 0||quantity > 2304) {
                    pl->sendMessage("无效数字，不在正确范围(0~2304)");
                }
                if (quantity <= 0) return;
                int rest=removePlayerItems(pl, TypeName, quantity);
                LLMoney_Add(pl->getXuid(), Price * rest);
                if (rest==0) {

                    pl->sendMessage("出售成功");
                } else {
                    pl->sendMessage("你没有足够的库存，已经出售你拥有的"+std::to_string(rest)+"个");
                }

                // 处理 goBack 字段
                if (std::get<unsigned long long>(rst->at("goBack"))==1) {
                    sellForm(pl);
                }

            } catch (...) {
                pl->sendMessage("输入无效，请输入正整数");
            }//r


        } else {
            player.sendMessage("面板已取消");
        }
    });

}

// 购买商品选择界面
void buyForm(Player* pl) {
auto newForm=new ll::form::SimpleForm;
newForm->setTitle("§d买入物品");
    newForm->setContent("§l§b请选择购买物品");
    newForm->appendButton("bread\n商品","textures/items/bread.png","path");
    //textures/items/experience_bottle.png
    newForm->appendButton("经验瓶\n商品","textures/items/experience_bottle.png","path");
    //textures/items/potato_baked.png
    newForm->appendButton("烤马铃薯\n商品","textures/items/potato_baked.png","path");
    //textures/items/potato_poisonous.png
    newForm->appendButton("毒马铃薯\n商品","textures/items/potato_poisonous.png","path");
    newForm->appendButton("返回");
    newForm->sendTo(*pl, [pl](Player& player, int selected, ll::form::FormCancelReason reason) {
        switch (selected) {
            case 0: {
                buyThingForm(pl,"minecraft:bread",10);
                break;
            }
            case 1: {
                buyThingForm(pl,"minecraft:experience_bottle",1);
                break;
            }
            case 2: {
                buyThingForm(pl,"minecraft:baked_potato",2);
                break;
            }
            case 3: {
                buyThingForm(pl,"minecraft:poisonous_potato",8);
                break;
            }

            case 4: {
                sendShopForm(pl);
                break;
            }

            case -1: {
                player.sendMessage("面板已关闭");
                break;
            }

        }
    });
}

// 出售商品选择界面
void sellForm(Player* pl) {
    auto newForm=new ll::form::SimpleForm;
    newForm->setTitle("§d卖出");
    newForm->setContent("§l§b请选择出售物品");
    //textures/items/wheat.png1
    newForm->appendButton("小麦\n商品","textures/items/wheat.png","path");
    //textures/items/seeds_wheat.png2
    newForm->appendButton("小麦种子\n商品","textures/items/seeds_wheat.png","path");
    //textures/items/carrot.png3
    newForm->appendButton("胡萝卜\n商品","textures/items/carrot.png","path");
    //textures/items/potato.png4
    newForm->appendButton("马铃薯\n商品","textures/items/potato.png","path");
    //textures/blocks/melon_top.png5
    newForm->appendButton("西瓜块\n商品","textures/blocks/melon_top.png","path");
    //textures/items/melon.png6
    newForm->appendButton("西瓜片\n商品","textures/items/melon.png","path");
    //textures/blocks/pumpkin_top.png7
    newForm->appendButton("南瓜块\n商品","textures/blocks/pumpkin_top.png","path");
    //textures/items/reeds8
    newForm->appendButton("甘蔗\n商品","textures/items/reeds.png","path");
    //textures/items/beetroot.png9
    newForm->appendButton("甜菜根\n商品","textures/items/beetroot.png","path");
    //textures/items/seeds_beetroot.png10
    newForm->appendButton("甜菜种子\n商品","textures/items/seeds_beetroot.png","path");
    //textures/items/apple.png11
    newForm->appendButton("苹果\n商品","textures/items/apple.png","path");
    //textures/items/fish_raw.png12
    newForm->appendButton("生鳕鱼\n商品","textures/items/fish_raw.png","path");
    //textures/items/fish_salmon_raw.png13
    newForm->appendButton("生鲑鱼\n商品","textures/items/fish_salmon_raw.png","path");
    //textures/items/fish_pufferfish_raw.png14
    newForm->appendButton("生河豚\n商品","textures/items/fish_pufferfish_raw.png","path");
    //textures/items/fish_clownfish_raw.png15
    newForm->appendButton("生热带鱼\n商品","textures/items/fish_clownfish_raw.png","path");
    //textures/items/rotten_flesh.png16
    newForm->appendButton("腐肉\n商品","textures/items/rotten_flesh.png","path");
    newForm->appendButton("返回");
    newForm->sendTo(*pl, [pl](Player& player, int selected, ll::form::FormCancelReason reason) {
        switch (selected) {
        case 0: {
            sellThingForm(pl,"minecraft:wheat",5);
            break;
        }
        case 1: {
            sellThingForm(pl,"minecraft:wheat_seeds",1);
            break;
        }
        case 2: {
            sellThingForm(pl,"minecraft:carrot",3);
            break;
        }
        case 3: {
            sellThingForm(pl,"minecraft:potato",3);
            break;
        }
        case 4: {
            sellThingForm(pl,"minecraft:melon",15);
            break;
        }
        case 5: {
            sellThingForm(pl,"minecraft:melon_slice",3);
            break;
        }
        case 6: {
            sellThingForm(pl,"minecraft:pumpkin",8);
            break;
        }
        case 7: {
            sellThingForm(pl,"minecraft:sugar_cane",5);
            break;
        }
        case 8: {
            sellThingForm(pl,"minecraft:beetroot",3);
            break;
        }
        case 9: {
            sellThingForm(pl,"minecraft:beetroot_seeds",1);
            break;
        }
        case 10: {
            sellThingForm(pl,"minecraft:apple",10);
            break;
        }
        case 11: {
            sellThingForm(pl,"minecraft:cod",5);
            break;
        }
        case 12: {
            sellThingForm(pl,"minecraft:salmon",5);
            break;
        }
        case 13: {
            sellThingForm(pl,"minecraft:pufferfish",8);
            break;
        }
        case 14: {
            sellThingForm(pl,"minecraft:tropical_fish",10);
            break;
        }
        case 15: {
            sellThingForm(pl,"minecraft:rotten_flesh",2);
            break;
        }
        case 16: {
                    sendShopForm(pl);
                    break;
                }
        case -1: {
            player.sendMessage("面板已关闭");
            break;
        }
        }
    });
}
bool runCmd(Player* player,std::string cmdContext) {
    if (!player) return false;
    CommandContext context = CommandContext(
        cmdContext,
        std::make_unique<PlayerCommandOrigin>(ll::service::getLevel(), player->getOrCreateUniqueID()),
        CommandVersion::CurrentVersion()
    );
    ll::service::getMinecraft()->mCommands->executeCommand(context, false);
    return true;
}
void MoneyPay(Player*pl,std::string xuid) {

    std::string pl2;
    if (auto play_er = ll::service::getLevel()->getPlayerByXuid(xuid)) {
        pl2 = play_er->getRealName();

    }else {
    auto plInfo = ll::service::PlayerInfo::getInstance().fromXuid(xuid);

        pl2 = plInfo->name;
    }

    auto newForm = new ll::form::CustomForm;
    newForm->setTitle("§d转账");
    newForm->appendLabel("§b当前选择玩家: §e"+pl2+"§b,\n你的余额: §e"+std::to_string(LLMoney_Get(pl->getXuid()))+"§b,\nTA的余额: §e"+std::to_string(LLMoney_Get(xuid))+"§b,§b\n转账税率: §e0.00");
    newForm->appendInput("money", "请输入转账金额: ");
    newForm->sendTo(*pl, [pl,xuid](Player& player, ll::form::CustomFormResult rst, ll::form::FormCancelReason reason) {

        int money = std::stoi(std::get<std::string>(rst->at("money")));
        if (money&&money<=LLMoney_Get(pl->getXuid())) {
            LLMoney_Trans(pl->getXuid(),xuid,money);
            player.sendMessage("§a转账成功!");
        }
        else {
            player.sendMessage("§c转账失败!: 经济不足/不是有效数字");
        }

    });
}
void playerSeOnline(Player* pl) {
    auto newForm=new ll::form::SimpleForm;
    newForm->setTitle("§d选择对象");
    newForm->setContent("§l§b请选择...");
    std::vector<std::string> listName;
    std::vector<std::string> listXuid;
    ll::service::getLevel()->forEachPlayer([&](Player& pl) {
        listName.push_back(pl.getRealName());
        newForm->appendButton(pl.getRealName());
        listXuid.push_back(pl.getXuid());
        return true;
    });

    newForm->sendTo(*pl, [pl, listXuid](Player& player, int selected, ll::form::FormCancelReason reason) {
        if (pl) {
            if (selected != -1) {
                MoneyPay(pl, listXuid[selected]);
                return;
            }
            player.sendMessage("面板已关闭");
        }



    });

}
void playerSeOffline(Player* pl) {
    auto newForm=new ll::form::SimpleForm;
    newForm->setTitle("§d选择对象");
    newForm->setContent("§l§b请选择...");
    std::vector<std::string> listName;
    std::vector<std::string> listXuid;
    for (auto entry : ll::service::PlayerInfo::getInstance().entries()) {
        listName.push_back(entry.name);
        newForm->appendButton(entry.name);
        listXuid.push_back(entry.xuid);
    }
    newForm->sendTo(*pl, [pl, listXuid](Player& player, int selected, ll::form::FormCancelReason reason) {
        if (pl) {
            if (selected != -1) {
                MoneyPay(pl, listXuid[selected]);
                return;
            }
            player.sendMessage("面板已关闭");
        }



    });
}
void playerCSe(Player* pl) {
    auto newForm=new ll::form::SimpleForm;
    newForm->setTitle("§d选择对象类别");
    newForm->appendButton("§l§2在线玩家");
    newForm->appendButton("§l§b离线玩家");
    newForm->sendTo(*pl, [pl](Player& player, int se, ll::form::FormCancelReason reason) {
        if (pl) {
            switch (se) {
                case 0: {
                    playerSeOnline(pl);
                    break;
                }
                case 1: {
                    playerSeOffline(pl);
                    break;

                }
                case -1: {
                    player.sendMessage("面板已关闭");
                    break;
                }
            }
        }

    });
}
void moneyMain(Player* pl) {
    auto newForm=new ll::form::SimpleForm;
    newForm->setContent("§l§b请选择...");
    newForm->setTitle("§d经济系统");
    newForm->appendButton("§l§2转账");
    newForm->appendButton("§l§e查看排行榜");
    newForm->appendButton("§l§b查看流水账");
    if (pl->isOperator()) {
        newForm->appendButton("§l§dOP快捷管理");
    }
    newForm->sendTo(*pl, [pl](Player& player, int selected, ll::form::FormCancelReason reason) {
        switch (selected) {
            case 0: {
                playerCSe(pl);
                break;
            }
            case 1: {
                bool success = runCmd(pl,"money top");
                if (!success) {
                    player.sendMessage("§l§c获取排行榜失败");
                }
                break;
            }
            case 2: {
                bool success = runCmd(pl,"money hist");
                if (!success) {
                    player.sendMessage("§l§c获取流水账失败");
                }
                break;
            }
            case 3: {
                if (pl->isOperator()) {
                    pl->sendMessage("§l§d自己用/money指令管理 指令提示很明白 写ui很麻烦 懒得写");
                }
                break;
            }
            case -1: {
                player.sendMessage("面板已关闭");
                break;
            }
        }
    });
}

bool MyMod::enable() {
    getSelf().getLogger().debug("Enabling...");



    server.setOnClientMessageCallback([this](std::shared_ptr<ix::ConnectionState> connectionState, ix::WebSocket & webSocket, const ix::WebSocketMessagePtr & msgws) {
        // 处理客户端消息
        if (msgws->type == ix::WebSocketMessageType::Open) {
             getSelf().getLogger().info("New connection from: " + connectionState->getRemoteIp() );
        } else if (msgws->type == ix::WebSocketMessageType::Message) {
            getSelf().getLogger().info("Received: "+msgws->str);
            std::string outputStr;
            auto        origin =
                ServerCommandOrigin("Server", ll::service::getLevel()->asServer(), CommandPermissionLevel::Owner, 0);
            auto command = ll::service::getMinecraft()->mCommands->compileCommand(
                HashedString(msgws->str),
                origin,
                static_cast<CurrentCmdVersion>(CommandVersion::CurrentVersion()),
                [&](std::string const& err) { outputStr.append(err).append("\n"); }
            );
            if (command) {
                CommandOutput output(CommandOutputType::AllOutput);
                command->run(origin, output);
                static std::shared_ptr<const Localization> localization =
                    getI18n().getLocaleFor(getI18n().getCurrentLanguage()->mCode);
                for (auto& msg : output.mMessages) {
                    outputStr += getI18n().get(msg.mMessageId, msg.mParams, localization).append("\n");
                }
                if (outputStr.ends_with('\n')) {
                    outputStr.pop_back();
                }
            }
            if (outputStr.ends_with('\n')) {
                outputStr.pop_back();
            }

            webSocket.send(outputStr, msgws->binary);
        }
    });

    auto res = server.listen();
    if (!res.first) {
        getSelf().getLogger().error("Failed to start WebSocket server: " + res.second);

    }

    server.disablePerMessageDeflate();
    server.start();














    auto& cmd = ll::command::CommandRegistrar::getInstance(false)
                .getOrCreateCommand("shop", "商店", CommandPermissionLevel::Any);

    cmd.overload().execute([&](CommandOrigin const& origin, CommandOutput& output) {
           auto entity = origin.getEntity();
        if (entity && entity->isPlayer()) {
            auto pl   = (Player*)entity;
        sendShopForm(pl);}
    });
    cmd.overload().text("buy").execute([&](CommandOrigin const& origin, CommandOutput& output) {
        auto entity = origin.getEntity();
        if (entity && entity->isPlayer()) {
            auto pl   = (Player*)entity;
            buyForm(pl);

        }
    });
    cmd.overload().text("sell").execute([&](CommandOrigin const& origin, CommandOutput& output) {
        auto entity = origin.getEntity();
        if (entity && entity->isPlayer()) {
            auto pl   = (Player*)entity;
            sellForm(pl);

        }
    });
    cmd.overload().text("gui").execute([&](CommandOrigin const& origin, CommandOutput& output) {
        auto entity = origin.getEntity();
        if (entity && entity->isPlayer()) {
            auto pl   = (Player*)entity;
            sendShopForm(pl);
        }
    });

    //copy from llmoney

using namespace ll::i18n_literals;

struct QueryMoney {
    std::string playerName;
};

struct QueryMoneySelector {
    CommandSelector<Player> player;
};

enum MoneyOperation : int { add = 0, reduce = 1, set = 2, pay = 3 };

struct OperateMoney {
    MoneyOperation operation;
    std::string    playerName;
    int            amount;
};

enum MoneyOperationSelector : int { adds = 0, reduces = 1, sets = 2 };

struct OperateMoneySelector {
    MoneyOperationSelector  operation;
    CommandSelector<Player> player;
    int                     amount;
};

struct MoneyOthers {
    std::string playerName;
    int         time = 0;
};

struct TopMoney {
    int number;
};

    using ll::command::CommandRegistrar;
    auto& command = ll::command::CommandRegistrar::getInstance(false).getOrCreateCommand(
        "money",
        "LegacyMoney's main command"_tr()
    );
    command.overload().execute([&](CommandOrigin const& origin, CommandOutput& output) {
        auto entity = origin.getEntity();
        if (entity && entity->isPlayer()) {
            auto pl   = (Player*)entity;
            moneyMain(pl);
        }
    });
    command.overload<QueryMoney>()
        .text("query")
        .optional("playerName")
        .execute([&](CommandOrigin const& origin, CommandOutput& output, QueryMoney const& param, Command const&) {
            if (param.playerName.empty()) {
                if (origin.getOriginType() != CommandOriginType::Player) {
                    output.error("Please type the name of player you want to query"_tr());
                } else {
                    Actor* actor = origin.getEntity();
                    if (actor) {
                        output.success(
                            "Your balance: "_tr()
                                .append("$")
                                .append(std::to_string(LLMoney_Get(static_cast<Player*>(actor)->getXuid())))
                        );
                    } else {
                        output.error("Player not found"_tr());
                    }
                }
            } else {
                if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                    auto info = ll::service::PlayerInfo::getInstance().fromName(param.playerName);
                    if (info.has_value()) {
                        output.success(
                            param.playerName
                            + "'s balance: "_tr()
                                  .append("$")
                                  .append(std::to_string(LLMoney_Get(info->xuid)))
                        );

                    } else {
                        output.error("Player not found"_tr());
                    }
                } else {
                    output.error("You don't have permission to do this"_tr());
                }
            }
        });
    command.overload<QueryMoneySelector>().text("querys").required("player").execute(
        [&](CommandOrigin const& origin, CommandOutput& output, QueryMoneySelector const& param, Command const&) {
            if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                if (param.player.results(origin).size()) {
                    auto it = param.player.results(origin).data;
                    for (Player* player : *it) {
                        if (player) {
                            output.success(
                                player->getRealName()
                                + "'s balance: "_tr()
                                      .append("$")
                                      .append(std::to_string(LLMoney_Get(player->getXuid())))
                            );
                        }
                    }
                } else {
                    output.error("Player not found"_tr());
                }
            } else {
                output.error("You don't have permission to do this"_tr());
            }
        }
    );
    command.overload<OperateMoney>()
        .required("operation")
        .required("playerName")
        .required("amount")
        .execute([&](CommandOrigin const& origin, CommandOutput& output, OperateMoney const& param, Command const&) {
            switch (param.operation) {
            case MoneyOperation::add: {
                if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                    auto info = ll::service::PlayerInfo::getInstance().fromName(param.playerName);
                    if (info.has_value()) {
                        if (LLMoney_Add(info->xuid, param.amount)) {
                            output.success(
                                "Added "_tr() + "$" + std::to_string(param.amount)
                                + " to "_tr() + param.playerName
                            );
                        } else {
                            output.error("Failed to add money"_tr());
                        }
                    } else {
                        output.error("Player not found"_tr());
                    }
                } else {
                    output.error("You don't have permission to do this"_tr());
                }
                break;
            }
            case MoneyOperation::reduce: {
                if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                    auto info = ll::service::PlayerInfo::getInstance().fromName(param.playerName);
                    if (info.has_value()) {
                        if (LLMoney_Reduce(info->xuid, param.amount)) {
                            output.success(
                                "Reduced "_tr() + "$"
                                + std::to_string(param.amount) + " to "_tr() + param.playerName
                            );
                        } else {
                            output.error("Failed to reduce money"_tr());
                        }
                    } else {
                        output.error("Player not found"_tr());
                    }
                } else {
                    output.error("You don't have permission to do this"_tr());
                }
                break;
            }
            case MoneyOperation::set: {
                if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                    auto info = ll::service::PlayerInfo::getInstance().fromName(param.playerName);
                    if (info.has_value()) {
                        if (LLMoney_Set(info->xuid, param.amount)) {
                            output.success(
                                "Set "_tr() + param.playerName + "'s money to "_tr()
                                + "$" + std::to_string(param.amount)
                            );
                        } else {
                            output.error("Failed to set money"_tr());
                        }
                    } else {
                        output.error("Player not found"_tr());
                    }
                } else {
                    output.error("You don't have permission to do this"_tr());
                }
                break;
            }
            case MoneyOperation::pay: {
                if (origin.getOriginType() == CommandOriginType::Player) {
                    auto info = ll::service::PlayerInfo::getInstance().fromName(param.playerName);
                    if (info.has_value()) {
                        Actor* fromActor = origin.getEntity();
                        if (fromActor) {
                            LLMoney_Trans(static_cast<Player*>(fromActor)->getXuid(), info->xuid, param.amount);
                        } else {
                            output.error("Origin not found!"_tr());
                        }
                    } else {
                        output.error("Player not found"_tr());
                    }
                    break;
                } else {
                    output.error("Console is not allowed to use this command"_tr());
                }
            }
            default:
                break;
            }
        });
    command.overload<OperateMoneySelector>()
        .required("operation")
        .required("player")
        .required("amount")
        .execute(
            [&](CommandOrigin const& origin, CommandOutput& output, OperateMoneySelector const& param, Command const&) {
                switch (param.operation) {
                case MoneyOperationSelector::adds: {
                    if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                        if (param.player.results(origin).size()) {
                            auto it = param.player.results(origin).data;
                            for (Player* player : *it) {
                                if (LLMoney_Add(player->getXuid(), param.amount)) {
                                    output.success(
                                        "Added "_tr() + "$"
                                        + std::to_string(param.amount) + " to "_tr() + player->getRealName()
                                    );
                                } else {
                                    output.error("Failed to reduce money"_tr());
                                }
                            }
                        } else {
                            output.error("Player not found"_tr());
                        }
                    } else {
                        output.error("You don't have permission to do this"_tr());
                    }
                    break;
                }
                case MoneyOperationSelector::reduces: {
                    if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                        if (param.player.results(origin).size()) {
                            auto it = param.player.results(origin).data;
                            for (Player* player : *it) {
                                if (LLMoney_Reduce(player->getXuid(), param.amount)) {
                                    output.success(
                                        "Reduced "_tr() + "$"
                                        + std::to_string(param.amount) + " to "_tr() + player->getRealName()
                                    );
                                } else {
                                    output.error("Failed to reduce money"_tr());
                                }
                            }
                        } else {
                            output.error("Player not found"_tr());
                        }
                    } else {
                        output.error("You don't have permission to do this"_tr());
                    }
                    break;
                }
                case MoneyOperationSelector::sets: {
                    if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                        if (param.player.results(origin).size()) {
                            auto it = param.player.results(origin).data;
                            for (Player* player : *it) {
                                if (LLMoney_Set(player->getXuid(), param.amount)) {
                                    output.success(
                                        "Set "_tr() + "$"
                                        + std::to_string(param.amount) + " to "_tr() + player->getRealName()
                                    );
                                } else {
                                    output.error("Failed to set money"_tr());
                                }
                            }
                        } else {
                            output.error("Player not found"_tr());
                        }
                    } else {
                        output.error("You don't have permission to do this"_tr());
                    }
                    break;
                }
                default:
                    break;
                }
            }
        );
    command.overload<MoneyOthers>()
        .text("hist")
        .required("playerName")
        .optional("time")
        .execute([&](CommandOrigin const& origin, CommandOutput& output, MoneyOthers const& param, Command const&) {
            if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                auto info = ll::service::PlayerInfo::getInstance().fromName(param.playerName);
                if (info.has_value()) {
                    if (param.time) {
                        output.success(LLMoney_GetHist(info->xuid, param.time));
                    } else {
                        output.success(LLMoney_GetHist(info->xuid));
                    }
                } else {
                    output.error("Player not found"_tr());
                }
            } else {
                output.error("You don't have permission to do this"_tr());
            }
        });
    command.overload<MoneyOthers>().text("hist").optional("time").execute(
        [&](CommandOrigin const& origin, CommandOutput& output, MoneyOthers const& param, Command const&) {
            if (origin.getOriginType() == CommandOriginType::Player) {
                Actor* actor = origin.getEntity();
                if (actor) {
                    if (param.time) {
                        output.success(LLMoney_GetHist(static_cast<Player*>(actor)->getXuid(), param.time));
                    } else {
                        output.success(LLMoney_GetHist(static_cast<Player*>(actor)->getXuid()));
                    }
                } else {
                    output.error("Player not found"_tr());
                }
            } else {
                output.error("Console is not allowed to use this command"_tr());
            }
        }
    );
    command.overload<MoneyOthers>().text("purge").optional("time").execute(
        [&](CommandOrigin const& origin, CommandOutput& output, MoneyOthers const& param, Command const&) {
            if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                output.error(
                    "It's a dangerous operation which will clean all the economy history database, if you confrm "
                    "that, please type /money purge confirm "_tr()
                    + std::to_string(param.time)
                );
            } else {
                output.error("You don't have permission to do this"_tr());
            }
        }
    );
    command.overload<MoneyOthers>().text("purge").text("confirm").optional("time").execute(
        [&](CommandOrigin const& origin, CommandOutput& output, MoneyOthers const& param, Command const&) {
            if (origin.getPermissionsLevel() >= CommandPermissionLevel::GameDirectors) {
                LLMoney_ClearHist(param.time);
                output.success("Clear history successfully"_tr());
            } else {
                output.error("You don't have permission to do this"_tr());
            }
        }
    );
    command.overload<TopMoney>().text("top").optional("number").execute(
        [&](CommandOrigin const& origin, CommandOutput& output, TopMoney const& param, Command const&) {
            if (param.number) {
                auto rank = LLMoney_Ranking(
                    (param.number > 100 && origin.getPermissionsLevel() == CommandPermissionLevel::Any) ? 100
                                                                                                        : param.number
                );
                output.success("Money ranking:"_tr());
                for (auto i : rank) {
                    auto info = ll::service::PlayerInfo::getInstance().fromXuid(i.first);
                    if (info.has_value()) {
                        output.success("{} {}{}", info->name, "$", i.second);
                    }
                }
            } else {
                auto rank = LLMoney_Ranking(10);
                output.success("Money ranking:"_tr());
                for (auto i : rank) {
                    auto info = ll::service::PlayerInfo::getInstance().fromXuid(i.first);
                    if (info.has_value()) {
                        output.success("{} {}{}", info->name, "$", i.second);
                    }
                }
            }
        }
    );
    return true;


}

bool MyMod::disable() {
    getSelf().getLogger().debug("Disabling...");
    server.stop();
    // Code for disabling the mod goes here.
    return true;
}


} // namespace my_mod

LL_REGISTER_MOD(my_mod::MyMod, my_mod::MyMod::getInstance());
