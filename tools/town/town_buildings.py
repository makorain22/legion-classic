#!/usr/bin/env python3
"""The town set's buildings (Milestone 9.28) in content/rules/buildings.json.

Writes (or rewrites) one neutral building entry per piece of the town set,
after the other neutral buildings. The footprints must match the generator's
catalogue (engine/src/map/town_catalog.cpp) and the models' sizes
(engine/src/assets/town_models.cpp); tests/test_content.cpp checks both.

    python3 tools/town/town_buildings.py [content/rules/buildings.json]
"""
import json
import sys

# id (without "neutral_"), name, footprint, health, garrison, sight height (tiles), description
TOWN = [
    ("narrow_plaster", "Narrow House", (1, 2), 700, 8, 3, "A tall, narrow plastered house of three storeys, its gable to the street and shutters at the windows. Built wall to wall with its neighbours."),
    ("narrow_brick", "Flemish Town House", (1, 2), 800, 8, 3.2, "A brick house with a stepped gable, three storeys on a frontage of five metres."),
    ("narrow_timber", "Half-Timbered Town House", (1, 2), 650, 8, 3.2, "An old timber-framed town house, its upper floors jutting out over the street."),
    ("narrow_pink", "Narrow House (pink)", (1, 2), 700, 8, 3, "A narrow pink-washed house with blue shutters, one of a terrace."),
    ("shop_bakery", "Bakery", (1, 2), 700, 7, 3, "The baker's, with a yellow awning and a gilded sign hanging over the pavement."),
    ("shop_butcher", "Butcher's", (1, 2), 700, 7, 3, "The butcher's shop under its red and white awning."),
    ("shop_tailor", "Tailor's", (1, 2), 700, 7, 3, "A tailor's shop front with the family's rooms above."),
    ("shop_pharmacy", "Chemist's", (1, 2), 700, 7, 3, "The chemist's, its green cross on a bracket over the door."),
    ("shop_books", "Bookshop", (1, 2), 700, 7, 3, "A narrow brick bookshop with a green awning."),
    ("shop_barber", "Barber's", (1, 2), 700, 7, 3, "The barber's, with its striped pole by the door."),
    ("shop_cobbler", "Cobbler's", (1, 2), 700, 7, 3, "The cobbler's workshop, a gilded boot hanging over the street."),
    ("townhouse_ochre", "Town House (ochre)", (2, 2), 1300, 16, 3.2, "Three storeys of ochre plaster under a slate mansard, green shutters at every window."),
    ("townhouse_brick", "Brick Town House", (2, 2), 1500, 16, 3.2, "A solid brick town house with a hipped slate roof and a dormer."),
    ("townhouse_pink", "Town House (pink)", (2, 2), 1300, 16, 3, "A pink-washed town house with window boxes of geraniums."),
    ("townhouse_shop", "Shop and Flats", (2, 2), 1300, 14, 3.2, "A shop on the ground floor under a green awning, two floors of flats above."),
    ("townhouse_stone", "Stone Town House", (2, 2), 1700, 14, 2.6, "Two storeys of dressed stone with blue shutters and dormers in the slate roof."),
    ("corner_house", "Corner House", (2, 2), 1700, 20, 4.2, "A corner block of four storeys with a round turret and a cone on the corner: a fine lookout."),
    ("flats", "Block of Flats", (3, 2), 2400, 30, 3.6, "A 1930s block of flats: four storeys, balconies on the front, a flat roof."),
    ("suburban_villa", "Villa", (2, 2), 1100, 12, 2.6, "A detached villa behind its railings: a bay window, a porch, a hipped roof."),
    ("cottage_brick", "Brick Cottage", (2, 2), 950, 10, 1.8, "A low brick cottage with a dormer in the tiled roof."),
    ("cottage_thatch", "Thatched Cottage", (2, 2), 850, 10, 1.8, "A whitewashed cottage under a deep thatch, a hedge in front."),
    ("cottage_timber", "Timber-Framed Cottage", (2, 2), 800, 10, 2.2, "A one-storey half-timbered cottage under a steep roof."),
    ("farmhouse_brick", "Brick Farmhouse", (3, 2), 1400, 14, 2.6, "A two-storey brick farmhouse with a wing at one end."),
    ("farmhouse_timber", "Half-Timbered Farmhouse", (3, 2), 1200, 14, 3, "House, stable and barn under one vast roof, the barn doors at one end."),
    ("grocer", "Grocer's", (2, 2), 1100, 12, 2.6, "The grocer's: a green awning and crates of greens and apples on the pavement."),
    ("cafe", "Café", (2, 2), 1100, 12, 2.6, "A café with its striped awning and tables on the terrace."),
    ("ironmonger", "Ironmonger's", (2, 2), 1200, 12, 2.6, "The ironmonger's: buckets, ladders and tools at the door."),
    ("village_store", "Village Store", (2, 2), 900, 10, 2.4, "The village store and post office, a porch on posts along its front."),
    ("hotel", "Hotel", (3, 2), 2400, 30, 3.8, "A four-storey hotel with its name across the front and a porch over the door."),
    ("bank", "Bank", (2, 2), 2200, 16, 2.8, "A bank of pale stone behind a row of columns: thick walls and a strong room."),
    ("cinema", "Cinema", (3, 2), 1600, 20, 2.8, "The picture house: a canopy and marquee over the doors, a tower above them."),
    ("police_station", "Police Station", (2, 2), 1600, 14, 2.6, "The police station, with its lamp over the door."),
    ("post_office_civil", "Post Office", (2, 2), 1400, 14, 2.6, "The town post office, its letter box by the door."),
    ("school_big", "School", (4, 2), 2200, 28, 3.2, "A two-storey brick school with a bell turret; its playing field lies behind it."),
    ("orphanage", "Orphanage", (3, 3), 2600, 32, 3.4, "Three storeys round a little court, a clock over the door."),
    ("hospital", "Hospital", (4, 3), 3200, 40, 3.4, "A whitewashed hospital of three storeys in its grounds."),
    ("fire_station", "Fire Station", (2, 2), 1600, 14, 4.8, "The fire station: red engine doors and a tall hose tower that makes a fine lookout."),
    ("library", "Library", (2, 2), 1700, 12, 2.6, "A small stone library under a copper dome."),
    ("chapel", "Chapel", (2, 2), 1600, 16, 3.2, "A stone chapel with a bellcote over the door, its churchyard round it."),
    ("basilica", "Parish Church", (2, 4), 3200, 36, 6, "A long nave of stone behind a tall west tower and spire: the strongest building in town and its highest lookout."),
    ("mortuary_chapel", "Cemetery Chapel", (1, 2), 700, 6, 2.2, "The little chapel of the cemetery."),
    ("bandstand", "Bandstand", (2, 2), 300, 0, 0.8, "A bandstand in the park: iron posts under a copper roof."),
    ("gatehouse", "Lodge", (1, 1), 500, 5, 1.6, "The lodge at the gates of an estate."),
    ("chateau", "Château", (4, 3), 3600, 44, 4, "A château of pale stone with towers at its corners: a strongpoint for a company."),
    ("stables", "Stables", (3, 1), 700, 8, 1.6, "The estate's stable block with its clock turret."),
    ("orangery", "Orangery", (3, 1), 400, 4, 1.2, "A glass orangery with orange trees in tubs at the door."),
    ("greenhouse", "Greenhouse", (2, 1), 200, 0, 0.8, "A glasshouse for seedlings and tomatoes."),
    ("gazebo", "Garden Pavilion", (1, 1), 150, 0, 0.8, "A little pavilion in the garden."),
    ("clubhouse", "Clubhouse", (2, 1), 400, 6, 1.2, "The sports club's wooden clubhouse."),
    ("grandstand", "Grandstand", (3, 1), 500, 10, 1.4, "A wooden stand along the pitch."),
    ("factory_hall", "Factory Hall", (4, 3), 3000, 36, 3, "A brick works hall under a saw-tooth roof, its loading doors on the yard."),
    ("chimney_stack", "Factory Chimney", (1, 1), 900, 1, 6.5, "A tall brick chimney: a lookout for one man, and a landmark for miles."),
    ("sawmill", "Sawmill", (3, 2), 900, 10, 1.8, "An open shed over the saw bench, the engine house at one end."),
    ("brewery", "Brewery", (3, 3), 2600, 30, 4.6, "A brick brewery with its malt tower and cowl, barrels in the yard."),
    ("watermill", "Water Mill", (2, 2), 1600, 14, 2.8, "A stone mill with its wheel turning in the race."),
    ("smithy", "Smithy", (2, 2), 1100, 10, 1.8, "The blacksmith's forge, its anvil outside the open front."),
    ("garage", "Garage", (2, 2), 900, 8, 1.4, "A garage and its petrol pumps on the forecourt."),
    ("long_warehouse", "Warehouse", (4, 2), 2600, 30, 2.8, "A long brick warehouse with loading doors and hoists on both floors."),
    ("gasometer", "Gasometer", (2, 2), 1200, 0, 2.7, "The gasworks' holder inside its iron frame."),
    ("coal_shed", "Coal Shed", (2, 1), 400, 4, 1, "An open shed heaped with coal."),
    ("goods_shed", "Goods Shed", (3, 2), 1400, 16, 2, "The station's goods shed on its loading platform."),
    ("signal_box", "Signal Box", (1, 1), 500, 4, 2.2, "A signal box: a brick base, a glazed cabin on top."),
    ("big_barn", "Big Barn", (3, 2), 1100, 14, 3, "A big red-boarded barn with great doors and a hay door above."),
    ("hay_barn", "Hay Barn", (2, 2), 500, 6, 1.8, "An open barn on posts, stacked with hay."),
    ("cowshed", "Cowshed", (3, 1), 700, 8, 1.4, "A long low brick cowshed."),
    ("pigsty", "Pigsty", (2, 1), 400, 4, 0.8, "Stone sties and their pens."),
    ("granary", "Granary", (2, 1), 400, 4, 1.4, "A timber granary up on staddle stones."),
    ("dovecote", "Dovecote", (1, 1), 400, 2, 2.6, "A round stone dovecote."),
    ("cart_shed", "Cart Shed", (2, 1), 300, 4, 1, "An open-fronted shed for the carts."),
    ("izba_painted", "Painted Log House", (2, 2), 800, 10, 2, "A log house with carved, blue-painted window frames under a tin roof."),
    ("izba_big", "Big Log House", (3, 2), 1200, 16, 3, "A two-storey log house, its windows framed in blue."),
    ("wooden_church", "Wooden Church", (2, 3), 1400, 20, 5.2, "A log church with two onion domes and a porch tower."),
    ("kolkhoz_barn", "Collective Farm Barn", (4, 2), 1100, 16, 2, "A long boarded barn under a thatched roof."),
    ("wooden_store", "Village Shop", (2, 2), 800, 10, 2, "The village shop: a log house with a sign board and a porch."),
    ("townhouse_east", "Town House (east)", (2, 2), 1400, 16, 2.6, "Pale blue plaster and white pilasters under a tin hipped roof."),
    ("merchant_house", "Merchant's House", (3, 2), 1700, 18, 3, "A merchant's house: a brick ground floor with the shop, a log upper storey."),
    ("bathhouse", "Bathhouse", (1, 1), 400, 4, 1.2, "A little log bathhouse with its stove chimney."),
    ("courtyard_house", "Courtyard House", (3, 3), 2200, 24, 1.8, "Whitewashed walls round an inner court with a palm; flat roofs with parapets."),
    ("whitewash_house", "Whitewashed House", (2, 2), 1100, 12, 2.2, "A whitewashed house with blue shutters and a little balcony."),
    ("mosque", "Mosque", (3, 3), 2600, 24, 6, "A village mosque with its dome and minaret: the minaret is the best lookout for miles."),
    ("souk_shop", "Market Shop", (1, 2), 700, 6, 2, "An open shop front under a striped awning, its wares on the counter."),
    ("colonial_office", "Colonial Office", (3, 2), 1900, 20, 2.6, "Ochre walls behind a shaded arcade, green shutters, a tiled hipped roof."),
    ("olive_press", "Olive Press", (2, 2), 1100, 10, 1.6, "A stone press house, its millstone and jars in the yard."),
    ("caravanserai", "Caravanserai", (4, 3), 3200, 36, 2.4, "Thick walls round a great court, an arcade within and a gate tower: a fort in all but name."),
    ("bungalow", "Bungalow", (2, 2), 700, 10, 2, "A planter's bungalow up on posts, a veranda all round under a tin roof."),
    ("stilt_longhouse", "Longhouse", (3, 2), 600, 14, 2.6, "A bamboo longhouse on stilts under a deep palm thatch."),
    ("copra_shed", "Copra Shed", (3, 1), 300, 4, 1, "An open shed where the copra dries."),
    ("mission_church", "Mission Church", (2, 3), 1100, 16, 3.6, "A white wooden church with its bell tower over the door."),
    ("plantation_house", "Plantation House", (3, 3), 1800, 24, 3, "A two-storey white house with verandas on both floors."),
    ("trading_post", "Trading Post", (2, 2), 700, 8, 1.8, "The trading post: an open counter on the veranda, crates outside."),
    ("apartment_tall", "Tall Apartment House", (2, 2), 2200, 26, 4.6, "Five storeys of flats over shops, balconies on the front."),
    ("office_block", "Office Block", (3, 3), 3600, 40, 4.6, "A stone office block of five storeys: a fortress in the city."),
    ("department_store", "Department Store", (3, 3), 3000, 36, 3.8, "Four storeys of shop floors under a corner dome."),
    ("apartment_ruin", "Ruined Apartment House", (2, 2), 1200, 18, 3.4, "The burnt-out shell of an apartment house, open to the sky."),
    ("narrow_ruin", "Ruined Town House", (1, 2), 500, 6, 2.4, "What is left of a narrow brick house."),
    ("shop_ruin", "Ruined Shop", (2, 2), 900, 12, 2.4, "A shop and its flats, broken by shellfire."),
]


def entry(t):
    tid, name, fp, health, garrison, sight, desc = t
    e = {"id": "neutral_" + tid, "sightHeight": sight, "faction": "neutral", "armor": "structure", "name": name,
         "model": tid, "footprint": [fp[0], fp[1]], "health": health, "coverAround": 30, "autoTarget": False}
    if garrison:
        e["garrison"] = garrison
    e["description"] = desc
    return e


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "content/rules/buildings.json"
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    units = data["units"]
    ids = {"neutral_" + t[0] for t in TOWN}
    units[:] = [u for u in units if u["id"] not in ids]
    last = max(i for i, u in enumerate(units) if u.get("faction") == "neutral")
    units[last + 1:last + 1] = [entry(t) for t in TOWN]
    with open(path, "w", encoding="utf-8") as f:
        f.write(json.dumps(data, indent=2) + "\n")
    print(f"{len(TOWN)} town buildings written to {path}")


if __name__ == "__main__":
    main()
