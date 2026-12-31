#include "gtest/gtest.h"

#include "conf/ConfigManager.h"
#include "server/zone/ZoneProcessServer.h"
#include "server/zone/ZoneServer.h"
#include "server/zone/objects/draftschematic/DraftSchematic.h"
#include "server/zone/objects/installation/factory/FactoryObject.h"
#include "server/zone/objects/manufactureschematic/ManufactureSchematic.h"
#include "templates/intangible/DraftSchematicObjectTemplate.h"

namespace {

class IngredientSchematic : public ManufactureSchematicImplementation {
public:
	explicit IngredientSchematic(ManufactureSchematic* schematic) {
		_setStub(schematic);
	}

	void addRequirement(const String& type, const String& name) {
		BlueprintEntry item;
		item.setKey("part");
		item.setQuantity(1);
		item.setIdentical(false);
		item.setType(type);
		item.setDisplayedName(name);
		factoryBlueprint.addConsolidatedEntry(&item);
	}
};

class FactoryWithoutHopper : public FactoryObjectImplementation {
public:
	explicit FactoryWithoutHopper(FactoryObject* factory) {
		_setStub(factory);
	}

	bool requestedOutput = false;

	Reference<SceneObject*> getSlottedObject(const String& slot) override {
		if (slot == "output_hopper") {
			requestedOutput = true;
		}

		return nullptr;
	}
};

class FactoryProductionTest : public ::testing::Test {
protected:
	Reference<ZoneServer*> server = new ZoneServer(ConfigManager::instance());
	Reference<ZoneProcessServer*> processor = new ZoneProcessServer(server);
	Reference<DraftSchematic*> draft = new DraftSchematic();
	Reference<ManufactureSchematic*> schematic = new ManufactureSchematic();
	Reference<FactoryObject*> factory = new FactoryObject();
	Reference<IngredientSchematic*> recipe = new IngredientSchematic(schematic);
	Reference<FactoryWithoutHopper*> machine = new FactoryWithoutHopper(factory);

	static void SetUpTestSuite() {
		ConfigManager::instance()->loadConfigData();
	}

	void SetUp() override {
		schematic->_setImplementation(recipe);
		factory->_setImplementation(machine);

		{
			Locker lock(draft);
			draft->loadTemplateData(new DraftSchematicObjectTemplate());
		}
		{
			Locker lock(schematic);
			schematic->setDraftSchematic(draft);
			schematic->setPrototype(new TangibleObject());
		}

		Locker lock(factory);
		factory->initializeContainerObjectsMap();
		factory->setZoneProcessServer(processor);
		factory->setCustomObjectName("Factory", false);
		factory->putInContainer(schematic, 1);
		factory->setActive(true);
	}

	void expectShortage(const String& type, const String& name) {
		Locker lock(factory);
		recipe->addRequirement(type, name);
		factory->createNewObject();

		// A missing output hopper would also stop production. Check that we stopped before looking it up.
		EXPECT_FALSE(machine->requestedOutput);
		EXPECT_FALSE(factory->isActive());
	}
};

TEST_F(FactoryProductionTest, UnnamedComponent) {
	expectShortage("component", "");
}

TEST_F(FactoryProductionTest, UnnamedResource) {
	expectShortage("resource", "");
}

TEST_F(FactoryProductionTest, NamedComponent) {
	expectShortage("component", "Control unit");
}

TEST_F(FactoryProductionTest, NamedIngredientWithoutType) {
	expectShortage("", "Control unit");
}

TEST_F(FactoryProductionTest, NoShortage) {
	Locker lock(factory);
	factory->createNewObject();

	EXPECT_TRUE(machine->requestedOutput);
}

} // namespace
