/********************************************************************
	Minecraft: Pocket Edition - Decompilation Project
	Copyright (C) 2023 iProgramInCpp

	The following code is licensed under the BSD 1 clause license.
	SPDX-License-Identifier: BSD-1-Clause
 ********************************************************************/

//#include "Gui.hpp" // apparently this breaks building on clang or something
#include "client/app/Minecraft.hpp"
#include "client/gui/screens/inventory/CreativeScreen.hpp"
#include "client/gui/screens/IngameBlockSelectionScreen.hpp"
#include "client/gui/screens/ChatScreen.hpp"
#include "client/gui/screens/PauseScreen.hpp"
#include "client/gui/screens/inventory/InventoryScreen.hpp"
#include "client/renderer/entity/ItemRenderer.hpp"
#include "client/renderer/renderer/RenderMaterialGroup.hpp"
#include "renderer/ShaderConstants.hpp"
#include "client/renderer/Lighting.hpp"
#include "world/phys/HitResult.hpp"

#ifdef _MSC_VER
#pragma warning(disable : 4244)
#endif

Gui::Materials::Materials()
{
	MATERIAL_PTR(common, ui_vignette);
	MATERIAL_PTR(common, ui_overlay);
	MATERIAL_PTR(common, ui_invert_overlay);
	MATERIAL_PTR(common, ui_overlay_textured);
	MATERIAL_PTR(common, ui_invert_overlay_textured);
	MATERIAL_PTR(common, ui_crosshair);
}

#ifdef ENH_USE_GUI_SCALE_2
float Gui::GuiScale = 2.0f;
#else
float Gui::GuiScale = 3.0f;
#endif

float Gui::InvGuiScale = 1.0f / Gui::GuiScale;

int Gui::GuiWidth = Minecraft::GetWidthL();
int Gui::GuiHeight = Minecraft::GetHeightL();

bool Gui::_isVignetteAvailable = false; // false because PE never seemed to have it

Gui::Gui(Minecraft* pMinecraft)
{
	m_progress = 0;
	m_lastProgress = 0;
	m_lastDestroyProgress = 0;
	m_destroyProgress = 0;
	m_ticks = 0;
	field_A00 = "";
	field_A18 = 0;
	field_A1C = false;
	m_tbr = 1.0f;
	m_bInventoryUpdated = true;
	m_flashingSlotId = -1;
	m_flashingSlotStartTime = -1.0f;
	m_dropProgress = -1.0f;
	m_droppingSlotId = -1;
	m_bRenderMessages = true;
    m_bRenderHunger = false;
	m_feedbackMeshesBuilt = false;
	m_animatedCharacterTimer = 0;

	m_pMinecraft = pMinecraft;
}

MenuPointer Gui::CreateMenuPointer(bool isPressed)
{
	return MenuPointer(Mouse::getX() * Gui::InvGuiScale, Mouse::getY() * Gui::InvGuiScale, isPressed);
}

void Gui::addMessage(const std::string& s)
{
	// if the message contains a new line, add each line separately:
	if (s.find("\n") != std::string::npos)
	{
		std::istringstream ss(s);
		std::string line;
		while (std::getline(ss, line))
			addMessage(line);

		return;
	}

	Options& options = *m_pMinecraft->getOptions();
	Font& font = *m_pMinecraft->m_pFont;

	std::string str = s;
	int maxChatWidth = 320;
	if (options.getUiTheme() == UI_CONSOLE)
		maxChatWidth = GuiWidth - 50;

	while (font.width(str) > maxChatWidth)
	{
		size_t i = 2;
		for (; i < str.size(); i++)
		{
			std::string sstr = str.substr(0, i);

			// this sucks
			if (font.width(sstr) > maxChatWidth)
				break;
		}

		std::string sstr = str.substr(0, i - 1);
		addMessage(sstr);
		str = str.substr(i - 1);
	}

	if (m_guiMessages.size() > 50)
	{
		m_guiMessages.erase(m_guiMessages.end() - 1);
	}

	m_guiMessages.insert(m_guiMessages.begin(), GuiMessage(str, 0));
}

void Gui::setNowPlaying(const std::string& str)
{
	field_A00 = "Now playing: " + str;
	field_A18 = 60;
	field_A1C = true;
}

void Gui::flashSlot(int slotId)
{
	m_flashingSlotId = slotId;
	m_flashingSlotStartTime = m_pMinecraft->m_timer.m_lastUpdateTime;
}

void Gui::renderPumpkin(int var1, int var2)
{
	currentShaderColor = Color::WHITE;

	m_pMinecraft->m_pTextures->setSmoothing(true);
	m_pMinecraft->m_pTextures->loadAndBindTexture("misc/pumpkinblur.png");
	m_pMinecraft->m_pTextures->setSmoothing(false);

	Tesselator& t = Tesselator::instance;
	t.begin(4);
	t.vertexUV(0.0f, var2, -90.0f, 0.0f, 1.0f);
	t.vertexUV(var1, var2, -90.0f, 1.0f, 1.0f);
	t.vertexUV(var1, 0.0f, -90.0f, 1.0f, 0.0f);
	t.vertexUV(0.0f, 0.0f, -90.0f, 0.0f, 0.0f);
	t.draw(m_materials.ui_textured);
}

void Gui::renderVignette(float brightness, int width, int height)
{
	brightness = 1.0f - brightness;
	brightness = Mth::clamp(brightness, 0.0f, 1.0f);

	m_tbr += ((brightness - m_tbr) * 0.01f);

	m_pMinecraft->m_pTextures->setSmoothing(true);
	m_pMinecraft->m_pTextures->loadAndBindTexture("misc/vignette.png");
	m_pMinecraft->m_pTextures->setSmoothing(false);

	// @TODO: bake this mesh and use currentShaderColor for recoloring

	Tesselator& t = Tesselator::instance;
	t.begin(4);
	t.color(m_tbr, m_tbr, m_tbr);
	t.vertexUV(0.0f,  height, -90.0f, 0.0f, 1.0f);
	t.vertexUV(width, height, -90.0f, 1.0f, 1.0f);
	t.vertexUV(width, 0.0f,   -90.0f, 1.0f, 0.0f);
	t.vertexUV(0.0f,  0.0f,   -90.0f, 0.0f, 0.0f);
	t.draw(m_guiMaterials.ui_vignette);
}

void Gui::inventoryUpdated()
{
	m_bInventoryUpdated = true;
}

void Gui::render(float f, bool bHaveScreen)
{
	Minecraft& mc = *m_pMinecraft;
	GameRenderer& renderer = *mc.m_pGameRenderer;
	Textures& textures = *mc.m_pTextures;
    bool isPocket = mc.getOptions()->getUiTheme() == UI_POCKET;
	bool isConsole = mc.getOptions()->getUiTheme() == UI_CONSOLE;

	renderer.setupGuiScreen();

	if (bHaveScreen && isConsole)
	{
		m_animatedCharacterTimer = 0;
		return;
	}

	if (!mc.m_pLevel || !mc.m_pLocalPlayer)
	{
		m_animatedCharacterTimer = 0;
		return;
	}

	if (mc.getOptions()->m_fancyGraphics.get() && isVignetteAvailable() && !isConsole)
	{
		renderVignette(mc.m_pLocalPlayer->getBrightness(f), GuiWidth, GuiHeight);
	}

	ItemStack& headGear = mc.m_pLocalPlayer->m_pInventory->getArmor(Item::SLOT_HEAD);

	if (mc.getOptions()->m_thirdPerson.get() == TPM_FIRST && !headGear.isEmpty() && headGear.getId() == Tile::pumpkin->m_ID)
		renderPumpkin(GuiWidth, GuiHeight);

	renderProgressIndicator(GuiWidth, GuiHeight, f);

	currentShaderColor = Color::WHITE;

	MatrixStack::Ref matrix = MatrixStack::World.push();
	matrix->translate(Vec3(GuiWidth / 2, GuiHeight, 0));
	if (isConsole)
	{
		matrix->translate(Vec3(-3, -43, 0));
		matrix->scale(mc.getOptions()->m_hudSize.get());
	}
	if (mc.getLocalPlayerGameMode()->canHurtPlayer())
	{
		textures.loadAndBindTexture("gui/icons.png");

		Tesselator& t = Tesselator::instance;
		t.begin(160);
		t.voidBeginAndEndCalls(true);

		renderHearts(isPocket);
		renderArmor(isPocket);
		renderBubbles(isPocket);
        if (m_bRenderHunger)
            renderHunger(isPocket);

		t.voidBeginAndEndCalls(false);
		t.draw(m_materials.ui_textured);

		renderExperience();
	}

	float alpha = 1.0f;
#ifndef ENH_TRANSPARENT_HOTBAR
	alpha = 0.50f; // 0.65f on 0.12.1
#endif
	renderToolBar(f, alpha);
	matrix.release();

	if (m_bRenderMessages)
	{
		renderMessages(false);
	}

	// Disabled on non-Console UI Themes for now
	if (mc.getOptions()->m_animatedCharacter.get() && isConsole)
	{
		MatrixStack::Ref matrix = MatrixStack::World.push();
		matrix->translate(Vec3(GuiWidth / 20, GuiHeight / 20, 0));
		if (isConsole)
		{
			matrix->scale(mc.getOptions()->m_hudSize.get());
		}
		renderAnimatedCharacter(8, 4, f);
	}
}

void Gui::tick()
{
	if (field_A18 > 0)
		field_A18--;

	m_ticks++;

	if (m_animatedCharacterTimer > 0)
		m_animatedCharacterTimer--;

	for (size_t i = 0; i < m_guiMessages.size(); i++)
	{
		GuiMessage& msg = m_guiMessages[i];
		msg.field_18++;
	}

	LocalPlayer* pLocalPlayer = m_pMinecraft->m_pLocalPlayer;

	if (pLocalPlayer && !pLocalPlayer->isCreative())
	{
		_tickItemDrop();
	}
}

void Gui::renderSlot(int slot, int x, int y, float f)
{
	Minecraft& mc = *m_pMinecraft;
	LocalPlayer& player = *mc.m_pLocalPlayer;
	Inventory& inventory = *player.m_pInventory;

	ItemStack& item = inventory.tryGetLinkedItem(slot);
	if (item.isEmpty())
		return;

	{
		MatrixStack::Ref matrix;

		float var6 = ((float)item.m_popTime) - f;
		if (var6 > 0.0f)
		{
			float var7 = 1.0f + var6 / 5.0f;
			matrix = MatrixStack::World.push();
			matrix->translate(Vec3(x + 8, y + 12, 0));
			matrix->scale(Vec3(1.0f / var7, (var7 + 1.0f) / 2.0f, 1.0f));
			matrix->translate(Vec3(-(x + 8), -(y + 12), 0));
		}

		ItemRenderer::singleton().renderGuiItem(mc, item, x, y);
	}
}

void Gui::renderSlotText(int slot, int x, int y, float f)
{
	Minecraft& mc = *m_pMinecraft;
	LocalPlayer& player = *mc.m_pLocalPlayer;
	Inventory& inventory = *player.m_pInventory;

	ItemStack& item = inventory.tryGetLinkedItem(slot);
	if (item.isEmpty())
		return;

	ItemRenderer::singleton().renderGuiItemText(mc, item, x, y);
}

void Gui::renderSlotOverlay(int slot, int x, int y, float f)
{
	Minecraft& mc = *m_pMinecraft;
	LocalPlayer& player = *mc.m_pLocalPlayer;
	Inventory& inventory = *player.m_pInventory;

	ItemStack& item = inventory.tryGetLinkedItem(slot);
	if (item.isEmpty())
		return;

	ItemRenderer::singleton().renderGuiItemOverlay(mc, item, x, y);
}

void Gui::renderAnimatedCharacter(int x, int y, float partialTick)
{
	Minecraft& mc = *m_pMinecraft;
	
	if (!mc.m_pLocalPlayer) return;

	LocalPlayer& player = *mc.m_pLocalPlayer;
	if (player.isSneaking())
		m_animatedCharacterTimer = 10;
	else if (player.isSneaking())
		m_animatedCharacterTimer = 10;
	else if (player.m_bFlying)
		m_animatedCharacterTimer = 2;

	if (!m_animatedCharacterTimer) return;

	MatrixStack::Ref matrix = MatrixStack::World.push();

	constexpr int scale = 12;

	matrix->translate(Vec3(x, y, 50));
	matrix->scale(Vec3(-scale, scale, scale));
	matrix->rotate(180.0f, Vec3(0.0f, 0.0f, 1.0f));

	float prevYRot = player.m_rot.yaw;
	float prevXRot = player.m_rot.pitch;
	float prevYORot = player.m_oRot.yaw;

	constexpr float dx = -40;
	constexpr float dy = 10;

	matrix->rotate(135.0f, Vec3(0.0f, 1.0f, 0.0f));
	Lighting::turnOn(matrix);
	matrix->rotate(-135.0f, Vec3(0.0f, 1.0f, 0.0f));

	matrix->rotate(-Mth::atan(dy / 40.0f) * 20.0f, Vec3(1.0f, 0.0f, 0.0f));
	matrix->rotate(player.m_yBodyRot - (Mth::atan(dx / 40.0f) * 20), Vec3(0.0f, 1.0, 0.0f));
	player.m_rot.yaw = player.m_yBodyRot - 15.0f;
	player.m_oRot.yaw = player.m_rot.yaw;
	player.m_rot.pitch = -Mth::atan(dy / 40.0f) * 20.0f;

	EntityRenderer* renderer = EntityRenderDispatcher::instance->getRenderer(player.m_renderType);
	float oldShadowRadius = renderer->m_shadowRadius;
	renderer->m_shadowRadius = 0.0f;
	player.m_minBrightness = 1.0f;
	currentShaderColor = Color::WHITE;
	EntityRenderDispatcher::instance->m_rot.yaw = 180.0f;
	EntityRenderDispatcher::instance->render(player, Vec3::ZERO, 0.0f, 1.0f);
	player.m_minBrightness = 0.0f;
	renderer->m_shadowRadius = oldShadowRadius;
	player.m_rot.yaw = prevYRot;
	player.m_oRot.yaw = prevYORot;
	player.m_rot.pitch = prevXRot;

	Lighting::turnOff();
}

int Gui::getSlotIdAt(MenuPointer::Unit mouseX, MenuPointer::Unit mouseY)
{
	int scaledHeight = int(InvGuiScale * Minecraft::GetHeightL());

	if (mouseY >= scaledHeight)
		return -1;
	if (mouseY < scaledHeight - 19)
		return -1;

	int hotbarOffset = getNumSlots() * 20 / 2 - 2;
	int scaledWidth = int(InvGuiScale * Minecraft::GetWidthL());

	int slotX = (int(mouseX) - scaledWidth / 2 + hotbarOffset + 20) / 20;

	if (slotX >= 0)
		slotX--;

	if (slotX >= getNumSlots())
		slotX = -1;

	return slotX;
}

bool Gui::isInside(MenuPointer::Unit mouseX, MenuPointer::Unit mouseY)
{
	return getSlotIdAt(mouseX, mouseY) != -1;
}

void Gui::handleClick(MouseButtonType button, const MenuPointer& pointer)
{
	if (!pointer.isPressed)
		return;

	Minecraft& mc = *m_pMinecraft;

	// @TODO: add InGamePlayScreen at some point
	if (mc.useTouchscreen())
    {
		int cenX = GuiWidth / 2;

		if (pointer.y >= 1 && pointer.y < 19 && pointer.x >= cenX - 19 && pointer.x < cenX - 1)
		{
			mc.setScreen(new ChatScreen(false));
			return;
		}

		if (pointer.y >= 1 && pointer.y < 19 && pointer.x >= cenX && pointer.x < cenX + 18)
		{
            if (mc.isGamePaused())
                mc.resumeGame();
            else
                mc.pauseGame();
            return;
		}
	}

	int slot = getSlotIdAt(pointer.x, pointer.y);
	if (slot == -1)
		return;

	LocalPlayer& player = *mc.m_pLocalPlayer;

	// Final slot on touch opens inventory
	if (mc.useTouchscreen() && slot == getNumSlots() - 1)
	{
		if (mc.getLocalPlayerGameMode()->isSurvivalType())
			mc.getScreenChooser()->pushInventoryScreen(&player);
		else
			mc.getScreenChooser()->pushCreativeScreen(&player);
	}
	else
		player.m_pInventory->selectSlot(slot);
}

void Gui::handleScrollWheel(bool down)
{
	Minecraft& mc = *m_pMinecraft;
	LocalPlayer& player = *mc.m_pLocalPlayer;
	Inventory& inventory = *player.m_pInventory;

	Container::StackID stackId = inventory.getSelectedSlotNo();

	int maxItems = getNumUsableSlots() - 1;

	if (down)
	{
		if (stackId++ == maxItems)
			stackId = 0;
	}
	else
	{
		if (stackId-- == 0)
			stackId = maxItems;
	}

	inventory.selectSlot(stackId);
}

void Gui::handleUserAction(const ActionInfo& info)
{
	Minecraft& mc = *m_pMinecraft;
	LocalPlayer& player = *mc.m_pLocalPlayer;
	Options& options = *mc.getOptions();

	if (options.isAction(AID_CRAFTING, info))
	{
		if (mc.getLocalPlayerGameMode()->isSurvivalType())
			mc.getScreenChooser()->pushPlayerCraftingScreen(&player);
		else
			mc.getScreenChooser()->pushCreativeScreen(&player);
		return;
	}

	if (options.isAction(AID_INVENTORY, info))
	{
		mc.getScreenChooser()->pushInventoryScreen(&player);
		return;
	}

	if (options.isAction(AID_FOG, info))
	{
		options.m_viewDistance.set((options.m_viewDistance.get() + 1) % 4);
		return;
	}

	bool slotL = options.isAction(AID_SLOT_L, info);
	bool slotR = options.isAction(AID_SLOT_R, info);
	if (slotL || slotR)
	{
		int maxItems = getNumSlots() - 1;
		if (mc.useTouchscreen())
			maxItems--;
		Container::StackID* stackId = &player.m_pInventory->m_selectedStackId;

		if (slotR)
		{
			if (*stackId < maxItems)
				(*stackId)++;
			else
				*stackId = 0;
		}
		else if (slotL)
		{
			if (*stackId > 0)
				(*stackId)--;
			else
				*stackId = maxItems;
		}
		return;
	}

	if (options.isAction(AID_CHAT, info) || options.isAction(AID_CHAT_CMD, info))
	{
		if (!mc.m_pScreen)
			mc.setScreen(new ChatScreen(options.isAction(AID_CHAT_CMD, info)));
	}
}

void Gui::renderMessages(bool bShowAll)
{
	int scale = 1;  // scale is used to fix sizing issues when chatscreen is opened so it doesn't become enlarged in there, there's probably a better way to do this.
	int topEdge = GuiHeight - 49;

	if (!m_pMinecraft->m_pScreen)
		scale = 2;

	if (m_pMinecraft->useTouchscreen())
		topEdge = 49;

	if (m_pMinecraft->getOptions()->getUiTheme() == UI_CONSOLE)
		topEdge = GuiHeight - 123 * scale;

	for (size_t i = 0; i < m_guiMessages.size(); i++)
	{
		GuiMessage& msg = m_guiMessages[i];
		if (!bShowAll && msg.field_18 > 199)
			continue;

		int bkgdColor = 0x7F000000, textColor = 0xFFFFFFFF;

		if (m_pMinecraft->getOptions()->getUiTheme() == UI_CONSOLE)
			bkgdColor = 0x6B000000;

		float fade = 1.0f;

		if (!bShowAll)
		{
			fade = 10.0f * (1.0f - (float(msg.field_18) / 200.0f));
			if (fade <= 0.0f)
				continue;

			if (fade < 1.0f)
			{
				int x = int(fade * fade * 255.0f);
				if (x == 0)
					continue;

				bkgdColor = (x / 2) << 24;
				textColor = (x << 24) + 0xFFFFFF;
			}
		}

		if (m_pMinecraft->getOptions()->getUiTheme() == UI_CONSOLE)
		{
			fill(0, topEdge, GuiWidth, topEdge + 17 * scale, bkgdColor);
			m_pMinecraft->m_pFont->drawScalable(msg.msg, 35 * scale, topEdge + 3 * scale, textColor, scale);

			topEdge -= 17 * scale;
		}
		else
		{
			fill(2, topEdge, 322, topEdge + 9, bkgdColor);
			m_pMinecraft->m_pFont->drawShadow(msg.msg, 2, topEdge + 1, textColor);

			topEdge -= 9;
		}
	}
}

void Gui::renderHearts(bool topLeft)
{
	m_random.setSeed(m_ticks * 312871);

	LocalPlayer* player = m_pMinecraft->m_pLocalPlayer;

	bool b1 = player->m_invulnerableTime >= 10 && player->m_invulnerableTime / 3 % 2;

	int heartX;
	int heartYStart;

	if (topLeft)
	{
		heartX = -GuiWidth / 2 + 2;
		heartYStart = -GuiHeight + 2;
	}
	else
	{
		// @NOTE: At the default scale, this would go off screen.
		// Renders to the left of the hotbar, why?
		/*heartX = cenX - 191; // why?
		heartYStart = height - 10;*/
		
		int hotbarWidth = 2 + getNumSlots() * 20; // get hotbar width if number of slots change
		heartX = -hotbarWidth / 2;
		heartYStart = -32;
	}

	int playerHealth = player->m_health;
	int maxHealth = player->getMaxHealth();

	for (int healthNo = 1; healthNo <= maxHealth; healthNo += 2)
	{
		int heartY = heartYStart;

		if (playerHealth <= 4 && m_random.genrand_int32() % 2)
			heartY++;

		blit(heartX, heartY, 16 + b1 * 9, 0, 9, 9, 0, 0);

		if (b1)
		{
			if (healthNo < player->m_lastHealth)
				blit(heartX, heartY, 70, 0, 9, 9, 0, 0);
			else if (healthNo == player->m_lastHealth)
				blit(heartX, heartY, 79, 0, 9, 9, 0, 0);
		}

		if (healthNo < playerHealth)
			blit(heartX, heartY, 52, 0, 9, 9, 0, 0);
		else if (healthNo == playerHealth)
			blit(heartX, heartY, 61, 0, 9, 9, 0, 0);

		heartX += 8;
	}
}

void Gui::renderArmor(bool topLeft)
{
	int armor = m_pMinecraft->m_pLocalPlayer->m_pInventory->getArmorValue();
	if (armor <= 0)
		return;
	
	int hotbarWidth = (topLeft) ? 0 : (2 + getNumSlots() * 20);
	int armorX = (topLeft) ? (GuiWidth / 2 - 11) : (hotbarWidth / 2 - 9); // get hotbar width if number of slots change
	int armorY = (topLeft) ? 2 - GuiHeight : -32;

	if (armor > 0)
	{
		int maxHealth = m_pMinecraft->m_pLocalPlayer->getMaxHealth();
		for (int i = 1; i <= maxHealth; i += 2) // Armor tied to health at the moment
		{
			if (i < armor)
				blit(armorX, armorY, 34, 9, 9, 9, 0, 0);

			if (i == armor)
				blit(armorX, armorY, 25, 9, 9, 9, 0, 0);

			if (i > armor)
				blit(armorX, armorY, 16, 9, 9, 9, 0, 0);

			armorX -= 8;
		}
	}
}

void Gui::renderHunger(bool topLeft)
{

}

void Gui::renderBubbles(bool topLeft)
{
	LocalPlayer* player = m_pMinecraft->m_pLocalPlayer;

	if (player->isUnderLiquid(Material::water))
	{
		int breathRaw = player->m_airCapacity;
		int breathFull = int(ceilf((float(breathRaw - 2) * 10.0f) / 300.0f));
		int breathMeter = int(ceilf((float(breathRaw) * 10.0f) / 300.0f)) - breathFull;

        int bubbleX;
		int bubbleY;
        
        if (topLeft)
        {
            bubbleX = -GuiWidth / 2 + 2;
            bubbleY = -GuiHeight + 12;
        }
        else if (m_bRenderHunger)
        {
            // @TODO
            bubbleX = 2;
            bubbleY = 12;
        }
        else
        {
            // Renders to the left of the hotbar, why?
            /*bubbleX = cenX - 191;
            bubbleY = height - 19;*/
			
            int hotbarWidth = 2 + getNumSlots() * 20; // get hotbar width if number of slots change
            bubbleX = -hotbarWidth / 2;
            bubbleY = -41;
        }
        
		//@NOTE: Not sure this works as it should

		for (int bubbleNo = 0; bubbleNo < breathFull + breathMeter; bubbleNo++)
		{
			if (bubbleNo < breathFull)
				blit(bubbleX, bubbleY, 16, 18, 9, 9, 0, 0);
			else
				blit(bubbleX, bubbleY, 25, 18, 9, 9, 0, 0);

			bubbleX += 8;
		}
	}
}

void Gui::_buildFeedbackMeshes()
{
	if (m_feedbackMeshesBuilt)
		return;

	m_feedbackMeshesBuilt = true;

	constexpr int steps = 24;
	constexpr float radius = 40.0f;
	constexpr float radiusInner = radius * 0.95f;
	constexpr float fstep = 6.283185f / steps;

	Tesselator& t = Tesselator::instance;

	t.begin(4 * steps);
	for (int i = 0; i < steps; i++)
	{
		float a = i * fstep;
		float b = a + fstep;

		float aCos = Mth::cos(a);
		float bCos = Mth::cos(b);
		float aSin = Mth::sin(a);
		float bSin = Mth::sin(b);

		t.vertexUV(radiusInner * aCos, radiusInner * aSin, 0, 0, 1);
		t.vertexUV(radiusInner * bCos, radiusInner * bSin, 0, 1, 1);
		t.vertexUV(radius      * bCos, radius      * bSin, 0, 1, 0);
		t.vertexUV(radius      * aCos, radius      * aSin, 0, 0, 0);
	}
	m_feedbackOuter = t.end("feedback_outer", false);

	t.begin(mce::PRIMITIVE_MODE_TRIANGLE_LIST, steps * 3);
	for (int i = 0; i < steps; i++)
	{
		float a = i * fstep;
		float b = a + fstep;

		t.vertex(0, 0, 0);
		t.vertex(radiusInner * Mth::cos(b), radiusInner * Mth::sin(b), 0);
		t.vertex(radiusInner * Mth::cos(a), radiusInner * Mth::sin(a), 0);
	}
	m_feedbackInner = t.end("feedback_inner", false);
}

void Gui::_tickItemDrop()
{
	if (Mouse::isButtonDown(MOUSE_BUTTON_LEFT))
	{
		MenuPointer pointer = CreateMenuPointer(true);

		int slotId = getSlotIdAt(pointer.x, pointer.y);
		if (slotId >= 0 && slotId < getNumSlots() - 1)
		{
			if (slotId != m_droppingSlotId)
			{
				m_droppingSlotId = slotId;
				m_dropProgress = 1.0f;
				return;
			}

			m_dropProgress += 1.0f;
			if (m_dropProgress < 40.0f)
				return;

			Minecraft& mc = *m_pMinecraft;
			LocalPlayer& player = *mc.m_pLocalPlayer;
			Inventory& inventory = *player.m_pInventory;

			inventory.dropSlot(inventory.tryGetLinkedSlot(slotId));
			mc.m_pLevel->playSound(&player, "random.pop", 0.3f);
		}
	}

	m_droppingSlotId = -1;
	m_dropProgress = -1.0f;
}

void Gui::renderProgressIndicator(int width, int height, float f)
{
	Minecraft& mc = *m_pMinecraft;
	Textures& textures = *mc.m_pTextures;

	currentShaderColor = Color::WHITE;

	float breakProgress = m_progress;

	if (m_pMinecraft->useSplitControls())
	{
		textures.loadAndBindTexture("gui/icons.png");
		MatrixStack::Ref matrix = MatrixStack::World.push();
		matrix->translate(Vec3(width / 2, height / 2, 0));
		if (mc.getOptions()->getUiTheme() == UI_CONSOLE)
			matrix->scale(mc.getOptions()->m_hudSize.get());
		blit(-8, -8, 0, 0, 16, 16, 0, 0, &m_guiMaterials.ui_crosshair);
		return;
	}

	IInputHolder& input = *mc.m_pInputHolder;
	float feedbackAlpha = input.m_feedbackAlpha;

	if (feedbackAlpha > 1.0f)
		feedbackAlpha = 1.0f;
	else if (feedbackAlpha < 0.0f)
		feedbackAlpha = 0.0f;

	float smoothProgress = m_lastDestroyProgress + (m_destroyProgress - m_lastDestroyProgress) * f;

#ifdef ENH_NEW_FEEDBACK_INDICATOR
	if (breakProgress <= 0.0f && feedbackAlpha <= 0.0f && mc.m_hitResult.m_hitType == HitResult::NONE)
		return;

	_buildFeedbackMeshes();

	float xPos = InvGuiScale * input.m_feedbackX;
	float yPos = InvGuiScale * input.m_feedbackY;

	if (breakProgress > 0.0f)
	{
		currentShaderColor = Color(1.0f, 1.0f, 1.0f, feedbackAlpha * 0.8f);

		MatrixStack::Ref matrix = MatrixStack::World.push();
		matrix->translate(Vec3(xPos, yPos, 0.0f));
		m_feedbackOuter.render(m_materials.ui_fill_color);

		currentShaderColor = Color::WHITE;
		float scale = 0.5f + 0.5f * smoothProgress;
		matrix->scale(Vec3(scale, scale, 1.0f));
		m_feedbackInner.render(m_guiMaterials.ui_invert_overlay);

		matrix.release();
	}
	else
	{
		float displayAlpha = Mth::Min(feedbackAlpha * 0.4f, 0.4f);

		if (displayAlpha <= 0.0f)
			return;

		currentShaderColor = Color(1.0f, 1.0f, 1.0f, displayAlpha);

		MatrixStack::Ref matrix = MatrixStack::World.push();
		matrix->translate(Vec3(xPos, yPos, 0.0f));
		m_feedbackOuter.render(m_materials.ui_fill_color);
		matrix.release();
	}
#else
	if (breakProgress > 0.0f)
	{
		float xPos = input.m_feedbackX;
		float yPos = input.m_feedbackY;

		textures.loadAndBindTexture("gui/feedback_outer.png");
		currentShaderColor = Color::WHITE;
		blit(InvGuiScale * xPos - 44.0f, InvGuiScale * yPos - 44.0f, 0, 0, 88, 88, 256, 256, &m_guiMaterials.ui_overlay_textured);

		textures.loadAndBindTexture("gui/feedback_fill.png");

		float halfWidth = (40.0f * smoothProgress + 48.0f) / 2.0f;

		blit(InvGuiScale * xPos - halfWidth, InvGuiScale * yPos - halfWidth, 0, 0, halfWidth * 2, halfWidth * 2, 256, 256, &m_guiMaterials.ui_invert_overlay_textured);
	}
	else if (feedbackAlpha > 0.0f)
	{
		float xPos = InvGuiScale * input.m_feedbackX;
		float yPos = InvGuiScale * input.m_feedbackY;

		HitResult::HitResultType hitType = mc.m_hitResult.m_hitType;
		float displayAlpha = (hitType == HitResult::ENTITY)
			? Mth::Min(feedbackAlpha * 0.4f, 0.4f)
			: feedbackAlpha * 0.8f;

		textures.loadAndBindTexture("gui/feedback_outer.png");
		currentShaderColor = Color(1.0f, 1.0f, 1.0f, displayAlpha);
		blit(GuiScale * xPos - 44.0f, GuiScale * yPos - 44.0f, 0, 0, 88, 88, 256, 256, &m_guiMaterials.ui_overlay_textured);
	}
#endif
}

void Gui::renderExperience()
{

}

void Gui::renderToolBar(float f, float alpha)
{
	Minecraft& mc = *m_pMinecraft;
	Timer& timer = mc.m_timer;
	Options& options = *mc.getOptions();
	Textures& textures = *mc.m_pTextures;
	LocalPlayer& player = *mc.m_pLocalPlayer;

	currentShaderColor.a = alpha;

	Color oldColor = currentShaderColor;

	textures.loadAndBindTexture("gui/gui.png");

	m_blitOffset = -90.0f;

	//float v143 = Gui::InvGuiScale * Minecraft::GetHeightP(); // 0.3.3
	int v22 = /*v143*/ - 19;

	int nSlots = getNumSlots();
	int hotbarWidth = 2 + nSlots * 20;

	// hotbar
	blit(-hotbarWidth / 2, -22, 0, 0, hotbarWidth - 2, 22, 0, 0);
	
	// if there is a tenth hotbar slot, it is given another slot area (for mobile devices)
	if (hotbarWidth > 182)
	{
		int extraWidth = hotbarWidth - 182 + 2;
		int textureUV = 182 - extraWidth;
		blit(-hotbarWidth / 2 + 180, -22, textureUV, 0, extraWidth, 22, 0, 0);
	}

	Inventory& inventory = *player.m_pInventory;

	// slot drop progress
	if (m_droppingSlotId >= 0 && m_droppingSlotId < inventory.getNumHotbarSlots())
	{
		if (!inventory.getItem(inventory.tryGetLinkedSlot(m_droppingSlotId)).isEmpty())
		{
			int v30 = 20 * m_droppingSlotId + 1 + (hotbarWidth / 2) - 20 * nSlots;
			fill(v30, int(v22 + 16 - (((f + m_dropProgress) * 17) / 40)), v30 + 16, v22 + 16, 0x8000FF00);

			// ScreenRenderer::fill() resets this
			currentShaderColor = oldColor;
		}
	}
	
	blit(hotbarWidth / 2 - 2, -22, 180, 0, 2, 22, 0, 0);

	// selection mark
	blit(-1 - hotbarWidth / 2 + 20 * inventory.getSelectedSlotNo(), -23, 0, 22, 24, 22, 0, 0);

	// selected slot flash
	if (m_flashingSlotId >= 0)
	{
		float delta = timer.m_lastUpdateTime - m_flashingSlotStartTime;
		if (delta <= 0.2f)
		{
			int v115 = 20 * m_flashingSlotId + 1 + (hotbarWidth / 2) - 20 * nSlots;
			float v117 = Mth::cos(delta * 62.8f);
			fill(v115, v22, v115 + 16, v22 + 16, Color::FromRGBA(255, 255, 255, (v117 * -80.0f) + 81.0f));

			// ScreenRenderer::fill() resets this
			currentShaderColor = oldColor;
		}
		else
		{
			m_flashingSlotId = -1;
		}
	}

	// chat and pause button for mobile devices
	if (mc.useTouchscreen())
	{
		textures.loadAndBindTexture("gui/gui2.png");
		
		currentShaderColor.a = 0.5f;

		blit(-19, -GuiHeight + 1, 200, 82, 18, 18, 0, 0); // chat
		blit(0, -GuiHeight + 1, 200, 64, 18, 18, 0, 0); // pause

		currentShaderColor.a = alpha;
	}

	textures.loadAndBindTexture(C_BLOCKS_NAME);

	int diff = mc.useTouchscreen() ? 1 : 0;

	int slotX = -hotbarWidth / 2 + 3;
	for (int i = 0; i < nSlots - diff; i++)
	{
		renderSlot(i, slotX, v22, f);

		slotX += 20;
	}

	{
		MatrixStack::Ref matrix = MatrixStack::World.push();
		float posScale = 1.0f;
		int posY = -19;
		if (options.getUiTheme() == UI_POCKET)
		{
			float mtxScale = Gui::InvGuiScale + Gui::InvGuiScale;
			posScale = Gui::GuiScale * 0.5f;
			posY *= posScale;
			matrix->scale(Vec3(mtxScale, mtxScale, 1.0f));
		}

		slotX = -hotbarWidth / 2 + 3;
		for (int i = 0; i < nSlots - diff; i++)
		{
			renderSlotText(i, slotX * posScale, posY, f);

			slotX += 20;
		}
	}

	slotX = -hotbarWidth / 2 + 3;
	for (int i = 0; i < nSlots - diff; i++)
	{
		renderSlotOverlay(i, slotX, -19, f);

		slotX += 20;
	}

	m_bInventoryUpdated = false;

	// blit the "more items" button if using touch
	if (mc.useTouchscreen())
	{
		textures.loadAndBindTexture(C_TERRAIN_NAME);
		blit(hotbarWidth / 2 - 19, -19, 208, 208, 16, 16, 0, 0);
	}
}

int Gui::getNumSlots()
{
    Minecraft& mc = *m_pMinecraft;
    if (mc.getOptions()->getUiTheme() == UI_POCKET)
		return 6;

	return 9 + (m_pMinecraft->useTouchscreen() ? 1 : 0);
}

int Gui::getNumUsableSlots()
{
	return getNumSlots() - m_pMinecraft->useTouchscreen();
}

RectangleArea Gui::getRectangleArea(bool b)
{
	float centerX = Minecraft::GetWidthL() / 2;
	float hotbarWidthHalf = (10 * getNumSlots() + 5) / GuiScale;
	return RectangleArea(
		b ? (centerX - hotbarWidthHalf) : 0,
		Minecraft::GetHeightL() - 24.0f / GuiScale,
		centerX + hotbarWidthHalf,
		Minecraft::GetHeightL());
}
