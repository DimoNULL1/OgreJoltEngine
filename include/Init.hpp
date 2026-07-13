#pragma once

#include <string>
#include <vector>
#include <iostream>
#include <fstream>
#include <Windows.h>

#include <OgreRoot.h>
#include <OgreConfigFile.h>
#include <OgreSceneManager.h>
#include <OgreCamera.h>
#include <OgreWindow.h>
#include <OgreItem.h>
#include <OgreHlmsManager.h>
#include <OgreHlmsPbs.h>
#include <OgreHlmsUnlit.h>
#include <OgreArchiveManager.h>
#include <Compositor/OgreCompositorManager2.h>
#include <OgreTextureGpuManager.h>
#include <OgreAbiUtils.h>
#include <OgreTimer.h>
#include <OgreLogManager.h>
#include <Hlms/Pbs/OgreHlmsPbsDatablock.h> 
#include <OgreTextureBox.h>
#include <OgreStagingTexture.h>
#include <OgreFrameStats.h>
#include <OgreTextureGpu.h>

class Engine {
public:
    Ogre::HlmsManager* hlmsManager = nullptr;
    Ogre::Root* root = nullptr;
    Ogre::Window* window = nullptr;
    Ogre::SceneManager* sceneMgr = nullptr;
    Ogre::CompositorManager2* compMgr = nullptr;
    Ogre::Camera* camera = nullptr;

    ~Engine() {
        delete root;
    }

    std::string getBaseDir() {
        char buffer[MAX_PATH];
        GetModuleFileNameA(NULL, buffer, MAX_PATH);
        std::string posixPath(buffer);
        size_t pos = posixPath.find_last_of("\\/");
        return posixPath.substr(0, pos + 1);
    }

    // Старт огра
    bool initOgre(const std::string& appName = "Ogre3DEngine") {
        Ogre::AbiCookie cookie = Ogre::generateAbiCookie();
        Ogre::String pluginsPath = getBaseDir() + "plugins.cfg";
        Ogre::String logPath = getBaseDir() + "ogre.log";
        root = new Ogre::Root(&cookie, pluginsPath, "", logPath, appName);

        Ogre::RenderSystem* rs = root->getRenderSystemByName("Vulkan Rendering Subsystem");
        if (!rs) {
            MessageBoxA(NULL, "RenderSystem not found!", "Error", MB_OK);
            return false;
        }
        root->setRenderSystem(rs);
        root->initialise(false);
        return true;
    }

    // Создание окна
    bool createWindow(uint32_t width, uint32_t height, const std::string& title, bool fullscreen = false, const Ogre::NameValuePairList* customParams = nullptr) {
        Ogre::NameValuePairList params;
        if (customParams) {
            params = *customParams;
        }
        else {
            params["gamma"] = "true";
            params["vsync"] = "false";
        }
        window = root->createRenderWindow(title, width, height, fullscreen, &params);
        return window != nullptr;
    }

    // Регистрация HLMS
    bool setupHLMS() {
        Ogre::HlmsManager* hlm = root->getHlmsManager();
        Ogre::String basePath = getBaseDir();
        Ogre::ArchiveManager& archiveMgr = Ogre::ArchiveManager::getSingleton();

        Ogre::ArchiveVec commonLibrary;
        commonLibrary.push_back(archiveMgr.load(basePath + "/Media/Hlms/Common/Any", "FileSystem", true));
        commonLibrary.push_back(archiveMgr.load(basePath + "/Media/Hlms/Pbs/Any/Main", "FileSystem", true));
        commonLibrary.push_back(archiveMgr.load(basePath + "/Media/Hlms/Common/GLSL", "FileSystem", true));

        Ogre::Archive* archivePbs = archiveMgr.load(basePath + "/Media/Hlms/Pbs/GLSL", "FileSystem", true);
        Ogre::ArchiveVec pbsLibrary = commonLibrary;
        pbsLibrary.push_back(archiveMgr.load(basePath + "/Media/Hlms/Pbs/Any", "FileSystem", true));
        Ogre::HlmsPbs* hlmsPbs = OGRE_NEW Ogre::HlmsPbs(archivePbs, &pbsLibrary);
        hlm->registerHlms(hlmsPbs);

        Ogre::Archive* archiveUnlit = archiveMgr.load(basePath + "/Media/Hlms/Unlit/GLSL", "FileSystem", true);
        Ogre::ArchiveVec unlitLibrary = commonLibrary;
        unlitLibrary.push_back(archiveMgr.load(basePath + "/Media/Hlms/Unlit/Any", "FileSystem", true));
        Ogre::HlmsUnlit* hlmsUnlit = OGRE_NEW Ogre::HlmsUnlit(archiveUnlit, &unlitLibrary);
        hlm->registerHlms(hlmsUnlit);

        hlmsManager = hlm;

        if (!root->getHlmsManager()->getHlms(Ogre::HLMS_PBS) || !root->getHlmsManager()->getHlms(Ogre::HLMS_UNLIT)) {
            MessageBoxA(NULL, "HLMS handlers were not registered properly!", "Error", MB_OK);
            return false;
        }
        return true;
    }

    // Настройка всего
    void initResourcesAndScene(const std::string& workspaceDefName = "PbsMaterialsWorkspace") {
        Ogre::ResourceGroupManager& rgm = Ogre::ResourceGroupManager::getSingleton();

        // Регистрируем кучу файлов
        rgm.addResourceLocation(getBaseDir(), "FileSystem", "Root");
        rgm.addResourceLocation(getBaseDir() + "Models/Primitives", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/2.0/scripts/materials/Common/", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/2.0/scripts/materials/Common/GLSL", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/2.0/scripts/materials/Common/Any", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/Compute/Tools", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/Compute/Tools/Any", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/Compute/Tools/GLSL", "FileSystem", "Shaders");
        rgm.addResourceLocation(getBaseDir() + "Media/2.0/scripts/compositors/", "FileSystem", "Compositors");
        // Инициализируем
        rgm.initialiseResourceGroup("Root", false);
        rgm.loadResourceGroup("Root");
        rgm.initialiseResourceGroup("Shaders", false);
        rgm.loadResourceGroup("Shaders");
        rgm.initialiseResourceGroup("Compositors", false);
        rgm.loadResourceGroup("Compositors");

        sceneMgr = root->createSceneManager(Ogre::ST_GENERIC, 1, "MainSM");
        compMgr = root->getCompositorManager2();

        camera = sceneMgr->createCamera("MainCam");
        if (camera && window) {
            camera->setAspectRatio(Ogre::Real(window->getWidth()) / Ogre::Real(window->getHeight()));
            camera->setNearClipDistance(1.0f);
            camera->setFarClipDistance(1000.0f);
        }

        // Создаем воркспейс
        Ogre::TextureGpu* renderTarget = window->getTexture();
        compMgr->addWorkspace(sceneMgr, renderTarget, camera, workspaceDefName, true);
    }



    // Влом все инициализировать самому? Тебе сюда
    bool initializeDefault(uint32_t width, uint32_t height, const std::string& title) {
        if (!initOgre(title)) return false;
        if (!createWindow(width, height, title)) return false;
        if (!setupHLMS()) return false;
        initResourcesAndScene();
        setupDefaultLighting();
        return true;
    }

    std::vector<uint8_t> loadFile(const std::string& filePath) {
        std::ifstream file(filePath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return {};
        std::streamsize fileSize = file.tellg();
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> buffer(fileSize);
        file.read(reinterpret_cast<char*>(buffer.data()), fileSize);
        return buffer;
    }

    void loadSkybox(const std::string& relativePath = "sky.oitd") {
        std::vector<uint8_t> fileBytes = loadFile(getBaseDir() + relativePath);
        if (fileBytes.empty()) return;

        Ogre::DataStreamPtr stream(OGRE_NEW Ogre::MemoryDataStream(fileBytes.data(), fileBytes.size(), false));
        Ogre::Image2 image;
        image.load(stream, "oitd");

        Ogre::TextureGpuManager* txtManager = root->getRenderSystem()->getTextureGpuManager();
        Ogre::TextureGpu* skyTexture = txtManager->createTexture(
            "sky_manual_cubemap",
            Ogre::GpuPageOutStrategy::Discard,
            Ogre::TextureFlags::ManualTexture | Ogre::TextureFlags::PrefersLoadingFromFileAsSRGB,
            Ogre::TextureTypes::TypeCube, "General"
        );

        skyTexture->setResolution(image.getWidth(), image.getHeight(), image.getNumSlices());
        skyTexture->setPixelFormat(image.getPixelFormat());
        skyTexture->setNumMipmaps(image.getNumMipmaps());
        skyTexture->_transitionTo(Ogre::GpuResidency::Resident, nullptr, false);

        Ogre::StagingTexture* stagingTexture = txtManager->getStagingTexture(
            image.getWidth(), image.getHeight(), image.getDepth(), image.getNumSlices(), image.getPixelFormat()
        );
        stagingTexture->startMapRegion();
        Ogre::TextureBox dstBox = stagingTexture->mapRegion(
            image.getWidth(), image.getHeight(), image.getDepth(), image.getNumSlices(), image.getPixelFormat()
        );
        Ogre::TextureBox srcBox = image.getData(0);
        dstBox.copyFrom(srcBox);
        stagingTexture->stopMapRegion();
        stagingTexture->upload(dstBox, skyTexture, 0, nullptr, nullptr);
        txtManager->removeStagingTexture(stagingTexture);

        sceneMgr->setSky(true, Ogre::SceneManager::SkyCubemap, skyTexture);
    }

    void setAnisotropy(float amount, const Ogre::String& materialName) {
        Ogre::IdString id(materialName);
        Ogre::Hlms* hlmsPbs = hlmsManager->getHlms(Ogre::HLMS_PBS);
        Ogre::HlmsDatablock* datablock = hlmsPbs->getDatablock(id);

        if (datablock) {
            Ogre::HlmsPbsDatablock* pbsDatablock = static_cast<Ogre::HlmsPbsDatablock*>(datablock);

            // 1. Берем текущий сэмплерблок из диффузной карты (или любой другой)
            const Ogre::HlmsSamplerblock* currentBlock = pbsDatablock->getSamplerblock(Ogre::PBSM_DIFFUSE);

            Ogre::HlmsSamplerblock samplerBlockRef;
            if (currentBlock) {
                // 2. Копируем все старые настройки (включая Wrap, если он там был)
                samplerBlockRef = *currentBlock;
            }

            // 3. Перезаписываем только то, что относится к анизотропии
            samplerBlockRef.mMinFilter = Ogre::FO_ANISOTROPIC;
            samplerBlockRef.mMagFilter = Ogre::FO_ANISOTROPIC;
            samplerBlockRef.mMipFilter = Ogre::FO_ANISOTROPIC;
            samplerBlockRef.mMaxAnisotropy = amount;

            // 4. Получаем новый блок из пула и применяем
            const Ogre::HlmsSamplerblock* finalSamplerblock = hlmsManager->getSamplerblock(samplerBlockRef);

            pbsDatablock->setSamplerblock(Ogre::PBSM_DIFFUSE, *finalSamplerblock);
            pbsDatablock->setSamplerblock(Ogre::PBSM_NORMAL, *finalSamplerblock);
            pbsDatablock->setSamplerblock(Ogre::PBSM_ROUGHNESS, *finalSamplerblock);
        }
    }


    void FixWrap(const Ogre::String& materialName) {
        Ogre::IdString id(materialName);
        Ogre::Hlms* hlmsPbs = hlmsManager->getHlms(Ogre::HLMS_PBS);
        Ogre::HlmsDatablock* datablock = hlmsPbs->getDatablock(id);

        if (datablock) {
            Ogre::HlmsPbsDatablock* pbsDatablock = static_cast<Ogre::HlmsPbsDatablock*>(datablock);

            // 1. Берем текущий сэмплерблок, чтобы сохранить фильтрацию и анизотропию
            const Ogre::HlmsSamplerblock* currentBlock = pbsDatablock->getSamplerblock(Ogre::PBSM_DIFFUSE);

            Ogre::HlmsSamplerblock samplerBlockRef;
            if (currentBlock) {
                // Копируем все существующие настройки
                samplerBlockRef = *currentBlock;
            }

            // 2. Перезаписываем ТОЛЬКО режим адресации текстурных координат (развертку)
            samplerBlockRef.mU = Ogre::TAM_WRAP;
            samplerBlockRef.mV = Ogre::TAM_WRAP;
            samplerBlockRef.mW = Ogre::TAM_WRAP;

            // 3. Получаем зарегистрированный блок из пула HlmsManager
            const Ogre::HlmsSamplerblock* finalSamplerblock = hlmsManager->getSamplerblock(samplerBlockRef);

            // 4. Применяем обновленный блок ко всем основным картам материала
            pbsDatablock->setSamplerblock(Ogre::PBSM_DIFFUSE, *finalSamplerblock);
            pbsDatablock->setSamplerblock(Ogre::PBSM_NORMAL, *finalSamplerblock);
            pbsDatablock->setSamplerblock(Ogre::PBSM_ROUGHNESS, *finalSamplerblock);
        }
    }

    void setupDefaultLighting() {
        sceneMgr->setShadowFarDistance(250.0f);
        Ogre::HlmsPbs* hlmsPbs = static_cast<Ogre::HlmsPbs*>(hlmsManager->getHlms(Ogre::HLMS_PBS));
        if (hlmsPbs) {
            hlmsPbs->setShadowSettings(Ogre::HlmsPbs::ExponentialShadowMaps);

            Ogre::ColourValue skyColor(0.03f, 0.04f, 0.05f, 1.0f);
            Ogre::ColourValue groundColor(0.005f, 0.005f, 0.005f, 1.0f);
            Ogre::Vector3 upVector(0.0f, 1.0f, 0.0f);

            sceneMgr->setAmbientLight(skyColor, groundColor, upVector, 1.0f);
        }

        // ВОЗВРАЩАЕМ НАПРАВЛЕННЫЙ СВЕТ ДЛЯ КОРРЕКТНОЙ РАБОТЫ PBS КАРТ (NORMAL & ROUGHNESS):
        Ogre::Light* light = sceneMgr->createLight();
        Ogre::SceneNode* lightNode = sceneMgr->getRootSceneNode(Ogre::SCENE_DYNAMIC)->createChildSceneNode(Ogre::SCENE_DYNAMIC);
        lightNode->attachObject(light);
        light->setType(Ogre::Light::LT_DIRECTIONAL);
        light->setDirection(Ogre::Vector3(-1.0f, -1.0f, -1.0f).normalisedCopy());
        light->setCastShadows(true);
    }
};