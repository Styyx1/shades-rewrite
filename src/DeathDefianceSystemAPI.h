#pragma once

namespace DDS
{
	enum struct MortalState
	{
		Death,
		Downed,
		Immortal,
		Skip = Death,

	};

	namespace detail
	{
		enum Priority : uint16_t
		{
			None = 0,
			Low = 1,
			Medium = 128,
			High = 255,
			Critical = 256,	//Higher than what perks can provide
		};
	}
	
	using Priority = detail::Priority;


	struct DeathDefianceData
	{
		//10 should be large enough 

		static constexpr uint32_t TYPE_ID = 0;

		constexpr DeathDefianceData(RE::Actor* tar, RE::Actor* atk, std::string_view name, MortalState state, bool immediate) noexcept :
			_target{ tar },
			_attacker{ atk },
			_eventName{ name },
			_mortalState{ state },
			_immediateDeath{ immediate }
		{

		}

		constexpr bool IsOffsetValid(size_t offset) const noexcept
		{
#ifdef DPS_SOURCE
			return true;
#else
			return offset < size;
#endif

			
		}

#define RETURN_VALID_OFFSET(it) IsOffsetValid(offsetof(DeathDefianceData, it)) ? it : decltype(it){}

		RE::Actor* target() const noexcept { return RETURN_VALID_OFFSET(_target); }
		RE::Actor* attacker() const noexcept { return RETURN_VALID_OFFSET(_attacker); }
		std::string_view eventName() const noexcept { return RETURN_VALID_OFFSET(_eventName); }
		MortalState mortalState() const noexcept { return RETURN_VALID_OFFSET(_mortalState); }
		bool immediateDeath() const noexcept { return RETURN_VALID_OFFSET(_immediateDeath); }

#undef RETURN_VALID_OFFSET
		const size_t size = sizeof(DeathDefianceData);//Soft versioning system. If the offset exists at or beyond size it's too new for the sender
#ifndef DPS_SOURCE
	private:
#endif
		RE::Actor* _target = nullptr;
		RE::Actor* _attacker = nullptr;
		std::string_view _eventName{};
		MortalState _mortalState = MortalState::Death;
		bool _immediateDeath = false;
	};


	//This goes in the api file
	struct DeathRegisterBase
	{
		virtual ~DeathRegisterBase() = default;
		virtual bool AllowDelete() { return false; }//Most of these can live their lives as singletons.
		virtual MortalState GetDeathState(RE::Actor* target, RE::Actor* attacker, bool instant) = 0;
		virtual void OnDefyDeath(DeathDefianceData& data) {}
		virtual RE::BSString GetEventName(DeathDefianceData& data) = 0;//The name given when the event is sent. Parameters should allow for more descript names
	};


	using DeathFunction = MortalState(*)(RE::Actor*, RE::Actor*, bool);
	using OnDefyDeathEvent = void(*)(DeathDefianceData&);

}

namespace DeathDefianceSystemAPI
{
	using namespace DDS;

	enum Version
	{
		Version1,


		_Last,
		Current = _Last - 1
	};

	struct InterfaceVersion1
	{
		inline static constexpr auto VERSION = Version::Version1;

		virtual ~InterfaceVersion1() = default;

		/// <summary>
		/// Gets the current version of the interface.
		/// </summary>
		/// <returns></returns>
		virtual Version GetVersion() = 0;


		virtual void Register(DeathFunction func, OnDefyDeathEvent event, float priority, const std::string_view& name) = 0;
		

		//The thing that uses a unique pointer will be a wrapper most likely
		virtual void Register(DeathRegisterBase* base, float priority) = 0;

		virtual bool RegisterListener(OnDefyDeathEvent event) = 0;

		virtual bool RegisterListener(RE::BSTEventSink<DeathDefianceData>* sink) = 0;
	};

	using CurrentInterface = InterfaceVersion1;

	inline CurrentInterface* Interface = nullptr;




	/// <summary>
	/// Accesses the Arithmetic Interface, safe to call PostLoad
	/// </summary>
	/// <param name="version"> to request.</param>
	/// <returns>Returns void* of the interface, cast to the respective version.</returns>
	inline void* RequestInterface(Version version)
	{
		typedef void* (__stdcall* RequestFunction)(Version);

		constexpr std::string_view plugin_name = "DeathDefianceSystem.dll";

		static RequestFunction request_interface = nullptr;

		REX::W32::HINSTANCE API = REX::W32::GetModuleHandleW(L"DeathDefianceSystem.dll");

		if (API == nullptr) {
			logs::critical("DeathDefianceSystem.dll not found, API will remain non functional.");
			return nullptr;
		}

		request_interface = (RequestFunction)GetProcAddress(API, "DDS_RequestInterfaceImpl");

		if (request_interface) {
			if (static unsigned int once = 0; once++)
				logs::info("Successful module and request, DDS");

		}
		else {
			logs::critical("Unsuccessful module and request, DDS");
			return nullptr;
		}

		auto intfc = (CurrentInterface*)request_interface(version);

		return intfc;
	}

	/// <summary>
	/// Accesses the ActorValueGenerator Interface, safe to call PostLoad
	/// </summary>
	/// <typeparam name="InterfaceClass">is the class derived from the interface to use.</typeparam>
	/// <returns>Casts to and returns a specific version of the interface.</returns>
	template <class InterfaceClass = CurrentInterface>
	inline  InterfaceClass* RequestInterface()
	{
		static InterfaceClass* intfc = nullptr;

		if (!intfc) {
			intfc = reinterpret_cast<InterfaceClass*>(RequestInterface(InterfaceClass::VERSION));

			if constexpr (std::is_same_v<InterfaceClass, CurrentInterface>)
				Interface = intfc;
		}

		return intfc;
	}

}

