#include "scene.h"

void Scene::init(uint32_t now)
{
  env.init();
  fireworks.init(now);
}

void Scene::update(uint32_t now)
{
  env.update(now);
  fireworks.update(now);
}

void Scene::draw(WfCanvas &c, uint32_t now) const
{
  env.drawBackground(c, now);
  fireworks.draw(c, now);
}
