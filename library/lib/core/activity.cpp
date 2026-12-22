// SPDX-FileCopyrightText: 2020 natinusala
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include <aurore/core/activity.hpp>
#include <aurore/core/application.hpp>
#include <aurore/core/hot_reload.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/page_transition.hpp>
#include <aurore/core/top_screen.hpp>

using namespace aurore::literals;

namespace aurore
{

Activity::Activity()
{
}

Activity::Activity(View* view)
    : constructorView(view)
{
}

void Activity::setContentView(View* view)
{
    if (this->contentView)
    {
        this->contentView->setParentActivity(nullptr);
        this->contentView->willDisappear();
        delete this->contentView;
    }

    this->contentView = nullptr;
    this->swapContentView(view);
}

View* Activity::swapContentView(View* view)
{
    View* previous = this->contentView;
    if (previous)
        previous->setParentActivity(nullptr);

    this->contentView = view;
    this->contentGeneration++;
    if (!view)
        return previous;

    this->contentView->setParentActivity(this);
    // willAppear is only called when the activity is pushed onto the stack

    // bind= attributes read while the XML was inflated, before the view
    // knew its activity.
    this->contentView->resolveBindings(this);

    this->resizeToFitWindow();
    return previous;
}

void Activity::setTopScreenView(View* view)
{
    if (this->topScreenView)
    {
        this->topScreenView->setParentActivity(nullptr);
        this->topScreenView->willDisappear();
        this->topScreenView->freeView();
    }

    this->topScreenView = view;
    if (!view)
        return;
    view->setParentActivity(this);
    view->resolveBindings(this);
    view->setDimensions(TopScreen::getContentWidth(), TopScreen::getContentHeight());
    // Shown with the activity: now if it is already
    const auto stack = Application::getActivitiesStack();
    if (std::ranges::contains(stack, this))
        view->willAppear(true);
}

void Activity::registerModel(const std::string& name, DataModel* model)
{
    this->models[name] = model;
    if (this->contentView)
        this->contentView->resolveBindings(this);
}

void Activity::unregisterModel(const std::string& name)
{
    this->models.erase(name);
}

DataModel* Activity::getModel(const std::string& name)
{
    auto it = this->models.find(name);
    return it == this->models.end() ? nullptr : it->second;
}

void Activity::resizeToFitWindow()
{
    if (!this->contentView)
        return;

    this->contentView->setDimensions(Application::contentWidth, Application::contentHeight);
    this->applySafeArea();
    if (this->topScreenView)
        this->topScreenView->setDimensions(TopScreen::getContentWidth(), TopScreen::getContentHeight());
}

void Activity::applySafeArea()
{
    if (this->contentView)
        this->contentView->applySafeArea(SafeAreaEdges::ALL);
}

View* Activity::createContentView()
{
    return constructorView;
}

float Activity::getShowAnimationDuration(TransitionAnimation animation)
{
    if (!this->contentView)
        return 0;

    return this->contentView->getShowAnimationDuration(animation);
}

void Activity::onWindowSizeChanged()
{
    this->resizeToFitWindow();
    // The views too: Android's navigation changes with the window
    if (this->contentView)
        this->contentView->onWindowSizeChanged();
}

bool Activity::isTranslucent()
{
    if (!this->contentView)
        return true;

    return this->contentView->isTranslucent();
}

void Activity::willAppear(bool resetState)
{
    if (this->contentView)
        this->contentView->willAppear(resetState);
    if (this->topScreenView)
        this->topScreenView->willAppear(resetState);
}

void Activity::willDisappear(bool resetState)
{
    if (this->contentView)
        this->contentView->willDisappear(resetState);
    if (this->topScreenView)
        this->topScreenView->willDisappear(resetState);
}

void Activity::setInFadeAnimation(bool inFadeAnimation)
{
    if (this->contentView)
        this->contentView->setInFadeAnimation(inFadeAnimation);
}

void Activity::show(std::function<void(void)> cb, bool animate, float animationDuration)
{
    if (this->contentView)
        this->contentView->show(cb, animate, animationDuration);
}

void Activity::hide(std::function<void(void)> cb, bool animate, float animationDuration)
{
    if (this->contentView)
        this->contentView->hide(cb, animate, animationDuration);
}

bool Activity::isHidden()
{
    if (!this->contentView)
        return false;

    return this->contentView->isHidden();
}

ActionIdentifier Activity::registerAction(const std::string& hintText, const enum ControllerButton button, const ActionListener& actionListener, const bool hidden, const bool allowRepeating, const enum Sound sound)
{
    if (this->contentView)
        return this->contentView->registerAction(hintText, button, actionListener, hidden, allowRepeating, sound);

    return ACTION_NONE;
}

ActionIdentifier Activity::registerAction(const AuroreKeyCombination key, const ActionListener& actionListener, const bool allowRepeating)
{
    if (this->contentView)
        return this->contentView->registerAction(key, actionListener, allowRepeating);

    return ACTION_NONE;
}

void Activity::unregisterAction(ActionIdentifier identifier)
{
    if (this->contentView)
        this->contentView->unregisterAction(identifier);
}

ActionIdentifier Activity::registerExitAction(enum ControllerButton button)
{
    if (this->contentView)
        return this->contentView->registerAction("hints/exit"_i18n, button, [](View* view)
            { Application::quit(); return true; });

    return ACTION_NONE;
}

View* Activity::getDefaultFocus()
{
    if (!this->contentView)
        return nullptr;

    return this->contentView->getDefaultFocus();
}

void Activity::setAlpha(float alpha)
{
    if (this->contentView)
        this->contentView->setAlpha(alpha);
}

View* Activity::getContentView()
{
    return this->contentView;
}

View* Activity::getView(const std::string& id)
{
    if (!this->contentView)
        return nullptr;

    return this->contentView->getView(id);
}

Activity::~Activity()
{
    PageTransition::forget(this);

    if (HotReload::isEnabled())
        HotReload::forgetActivity(this);

    if (this->contentView)
    {
        this->contentView->willDisappear();

        this->contentView->freeView();
        this->contentView = nullptr;
    }
    if (this->topScreenView)
    {
        this->topScreenView->willDisappear();
        this->topScreenView->freeView();
        this->topScreenView = nullptr;
    }
}

} // namespace aurore
