#include "SoundInputManager.h"

void SoundInputManager::onInitialise()
{
  core = getCore();

  std::cout << "Initialise Sound Input Manager" << std::endl;

  entitySelf = getEntity();

  keyboard = core.lock()->getKeyboard();
  
  soundSource = entitySelf.lock()->getComponent<olivera::SoundSource>();
}

void SoundInputManager::onTick()
{
  playSound();
}

void SoundInputManager::playSound()
{
  for (auto it : keyboard.lock()->getKeyPressed())
  {
    if (it == SDL_SCANCODE_T)
    {
      soundSource->setIsPlaying(true);
      std::cout << "Sound Plays" << std::endl;
    }
  }
}
