#define CATCH_CONFIG_MAIN
#include "catch.hpp"
#include "payment/IPayment.hpp"
#include "payment/Cash.hpp"
#include "payment/CreditCard.hpp"
#include "payment/PayPal.hpp"
#include <memory>

TEST_CASE("Payment Strategy Logic", "[payment][FRS-3.4][L0]") {
    double amount = 150.0;

    SECTION("Cash Payment") {
        std::unique_ptr<IPayment> payment = std::make_unique<Cash>(amount);
        REQUIRE(payment->getAmount() == amount);
        REQUIRE(payment->getMethod() == Methods::Cash);
        REQUIRE(payment->getMethodStr() == "Cash");
    }

    SECTION("CreditCard Payment") {
        std::string cardNum = "1234-5678-9012-3456";
        std::unique_ptr<IPayment> payment = std::make_unique<CreditCard>(amount, cardNum);
        REQUIRE(payment->getAmount() == amount);
        REQUIRE(payment->getMethod() == Methods::CreditCard);
        REQUIRE(payment->getMethodStr() == "CreditCard");
        REQUIRE(static_cast<CreditCard*>(payment.get())->getCardNumber() == cardNum);
    }

    SECTION("PayPal Payment") {
        std::string email = "user@example.com";
        std::unique_ptr<IPayment> payment = std::make_unique<Paypal>(amount, email);
        REQUIRE(payment->getAmount() == amount);
        REQUIRE(payment->getMethod() == Methods::Paypal);
        REQUIRE(payment->getMethodStr() == "Paypal");
        REQUIRE(static_cast<Paypal*>(payment.get())->getEmail() == email);
    }
}
